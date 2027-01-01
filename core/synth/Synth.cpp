#ifdef FEATURE_SYNTH

#include "ProjectSoundsService.h"
#include "AutoBackupService.h"
#include "Synth.h"
#include "SdPaths.h"
#include "FileSystemAdapter.h"
#include "MidiAdapter.h"
#include "config.h"

#include "fileTransfer.h"




#include "PolySynth/Instrument.h"
#include "PolySynth/Mixer.h"
#include "PolySynth/PatchPool.h"
#include "PolySynth/PatchStore.h"
#include "PolySynth/Synth.h"
#include "PolySynth/config.h"

#include "PolyUtil/misc.h"
#include "fmt/core.h"

#include "util.h"
#include "util_math.h"

#include "PolySynth/Patch.h"
#include "fileManager.h"
#include "interruptsControl.h"
#include "mtStructs.h"
#include <numeric>

static const std::array kDefaultSettings = {
    SynthPartSettings{ .gainDb = Synth::kGainDefault,
                       .voiceCount = 1,
                       .synthType = 3,
                       .panning = Synth::kPanningDefault,
                       .patchName = {},
                       .reverbSend = Synth::kSendDefaultValue,
                       .delaySend = Synth::kSendDefaultValue,
                       .macroValue = { 0 } },
    SynthPartSettings{ .gainDb = Synth::kGainDefault,
                       .voiceCount = 1,
                       .synthType = 0,
                       .panning = Synth::kPanningDefault,
                       .patchName = {},
                       .reverbSend = Synth::kSendDefaultValue,
                       .delaySend = Synth::kSendDefaultValue,
                       .macroValue = { 0 } },
    SynthPartSettings{ .gainDb = Synth::kGainDefault,
                       .voiceCount = 1,
                       .synthType = 2,
                       .panning = Synth::kPanningDefault,
                       .patchName = {},
                       .reverbSend = Synth::kSendDefaultValue,
                       .delaySend = Synth::kSendDefaultValue,
                       .macroValue = { 0 } },
    SynthPartSettings{ .gainDb = -95,
                       .voiceCount = 0,
                       .synthType = 0,
                       .panning = 0,
                       .patchName = {},
                       .reverbSend = 0.0f,
                       .delaySend = 0.0f,
                       .macroValue = { 0 } },
};

#ifdef FEATURE_SYNTH

static constexpr int kFirstSendCC = MidiAdapter::kTrackCCRange.first;
static constexpr std::array<uint8_t, kSynthCCs> defaultCCs = {
    105, 106, 102, 103, kFirstSendCC + 1, kFirstSendCC, 107, 104
};

static constexpr std::array kMacroKnobNames = { "Sample Attack", "Sample Decay",     "Bit Depth",
                                                "Filter Cutoff", "Filter Resonance", "Overdrive",
                                                "Volume" };

static constexpr int kInstrumentTypeMult = 1000;
static constexpr auto kPatchNameFormat = "%02d-%02d "; // TT-PP type-program
static constexpr auto kPatchNameTypeLen = 3;           // 2 chars of type idx + '-'

// required because of forward declarations of polysynth classes in the header
Synth::Synth() = default;
Synth::~Synth() = default;

void Synth::init(Platform* platform, std::function<tiny_optional<float>()> getTempo)
{
    synth = polysynth::Synth::createSynth(
      [](size_t)
      {
          // We don't want to use modules requiring allocation
          assert(false);
          return nullptr;
      });

    FileSystemAdapter::staticInit();

    filesystem = platform->getFileSystem();
    synth->addFileSystem(
      polysynth::Synth::FileSystemId::kPatches,
      std::make_unique<FileSystemAdapter>([](::FileSystem* fs) { return std::string(SdPaths::dir(fs, SdPaths::kPatches)) + "/"; }, filesystem));
    synth->addFileSystem(
      polysynth::Synth::FileSystemId::kWorkspace,
      std::make_unique<FileSystemAdapter>([](::FileSystem*) { return std::string(kWorkspaceFolder) + "/"; }, filesystem));

    patchStore = synth->createPatchStore(polysynth::Synth::FileSystemId::kPatches, true);
    patchStoreWorkspace =
      synth->createPatchStore(polysynth::Synth::FileSystemId::kWorkspace, false);

    midiAdapter = std::make_unique<MidiAdapter>(nullptr);

    auto instruments = std::array<std::shared_ptr<polysynth::Instrument>, kSynthParts>{};
    for (auto& part : parts)
    {
        int partIdx = std::distance(parts.begin(), &part);
        auto& instrument = part.instrument;

        part.instrumentTypeId = kSynthTypes[partIdx];
        part.patchName = kInitPatchName;
        setPatch(partIdx, patchStore->createPatch(*part.instrumentTypeId), part.patchName);

        instrument = synth->createInstrument(partIdx);
        instrument->assignPatch(part.patch);
        instrument->connect(*midiAdapter);
        instrument->setVoiceCount(1);
        instrument->setMidiChannel(partIdx);

        instruments[partIdx] = instrument;
    }

    synth->setup(instruments, {}, nullptr, std::move(getTempo));

    for (int part = 0; part < kSynthParts; part++)
    {
        Synth::initSynthPartSettings(part, mtProject.values.synthPart[part]);
    }

    updateToSettings(mtProject.values);
}

::Midi* Synth::getVirtualMidiPort()
{
    return &*midiAdapter;
}

std::vector<std::string_view> Synth::getPatchList(int part)
{
    newFileManager.createPatchesFolder();

    return patchStore->listPatchesByType(*parts[part].instrumentTypeId); // a plugin's are in Patches/PLUG-<its name>
}

bool Synth::loadPatch(int part, const char* name)
{
    assert(part < kSynthParts);

    FileSystemAdapter::setPluginPart(isPlugin(part) ? part : -1); // a preset saved in another part
    const bool loaded = patchStore->loadPatch(name, *parts[part].patch, true);
    FileSystemAdapter::setPluginPart(-1);
    if (loaded)
    {
        sanitizePluginPatch(part);
        setPatch(part, std::move(parts[part].patch), name);
        return true;
    }

    return false;
}

bool Synth::savePatch(int part, const char* name)
{
    assert(part < kSynthParts);

    newFileManager.createPatchesFolder();

    if (name != nullptr)
    {
        parts[part].patchName = name;
    }

    return patchStore->savePatch(parts[part].patchName, *parts[part].patch);
}

bool Synth::savePatch(int part)
{
    assert(part < kSynthParts);

    return savePatch(part, nullptr);
}

void Synth::initPatch(int part)
{
    assert(part < kSynthParts);

    std::shared_ptr<polysynth::Patch> newPatch =
      patchStore->createPatch(*parts[part].instrumentTypeId);

    DISABLE_AUDIO_INTERRUPTS();
    parts[part].instrument->assignPatch(newPatch);
    ENABLE_AUDIO_INTERRUPTS();

    setPatch(part, std::move(newPatch), kInitPatchName);
    savePatchToWorkspace(part);
}

void Synth::savePatchToWorkspace(int part)
{
    if (isPluginSilent(part)) // its plugin is missing: the patch on the card is all there is
    {
        parts[part].patchDirty = false;
        return;
    }
    project_sounds_service::beforePatch(); // TG-177
    auto_backup_service::changed();
    patchStoreWorkspace->savePatch(fmt::format("{}", part), *parts[part].patch);
    project_sounds_service::changed(); // TG-177
    parts[part].patchDirty = false;
}

bool Synth::loadPatchFromWorkspace(int part, std::optional<std::string> overrideName)
{
    bool fileLoaded = true;
    if (overrideName)
    {
        parts[part].patchName = std::move(*overrideName);
    }
    if (isPluginSilent(part))
    {
        parts[part].patchDirty = false;
        return true;
    }

    if (!patchStoreWorkspace->loadPatch(fmt::format("{}", part), *parts[part].patch, true))
    {
        if (!loadPatch(part, parts[part].patchName.c_str()))
        {
            initPatch(part);
            fileLoaded = false;
        }
    }

    sanitizePluginPatch(part);
    parts[part].patchDirty = false;
    return fileLoaded;
}

bool Synth::isComparing(int part)
{
    const Part& p = parts[part];
    return p.heard >= 0 && patchStoreWorkspace->loadPatchInstrumentType(fmt::format("{}{}", p.heard == 0 ? 'B' : 'A', part)) == p.instrumentTypeId;
}

Synth::Compare Synth::compare(int part, SynthPartSettings& settings, bool keep)
{
    Part& p = parts[part];
    const auto file = [part](int which) { return fmt::format("{}{}", which == 0 ? 'A' : 'B', part); };
    const auto remember = [&](int which)
    {
        if (!patchStoreWorkspace->savePatch(file(which), *p.patch))
            return false;
        (*p.compared)[which].name = p.patchName;
        std::copy(std::begin(settings.macroValue), std::end(settings.macroValue), std::begin((*p.compared)[which].macros));
        return true;
    };
    if (keep || !isComparing(part)) // also after another project or another model
    {
        p.heard = -1;
        if (p.compared == nullptr)
            p.compared = std::make_unique<std::array<Part::Other, 2>>();
        if (!remember(0))
            return Compare::kNotSaved;
        p.heard = 1;
        return Compare::kKept;
    }
    const int other = 1 - p.heard;
    if (!remember(p.heard))
        return Compare::kNotSaved;
    if (!patchStoreWorkspace->loadPatch(file(other), *p.patch, true))
    {
        (void)patchStoreWorkspace->loadPatch(file(p.heard), *p.patch, true);
        p.heard = -1;
        return Compare::kLost;
    }
    p.heard = static_cast<int8_t>(other);
    p.patchName = (*p.compared)[other].name;
    std::copy(std::begin((*p.compared)[other].macros), std::end((*p.compared)[other].macros), std::begin(settings.macroValue));
    p.patchDirty = true;
    return other == 0 ? Compare::kNowA : Compare::kNowB;
}

void Synth::saveDirtyWorkspacePatches()
{
    for (int part = 0; part < kSynthParts; part++)
    {
        if (parts[part].patchDirty)
        {
            savePatchToWorkspace(part);
        }
    }
}

void Synth::setVoiceCount(int part, int voiceCount)
{
    if (parts[part].instrument->getVoiceCount() != voiceCount)
    {
        DISABLE_AUDIO_INTERRUPTS();
        parts[part].instrument->setVoiceCount(voiceCount);
        ENABLE_AUDIO_INTERRUPTS();
    }

    assert(std::accumulate(parts.begin(),
                           parts.end(),
                           0,
                           [](int acc, const Part& part)
                           { return acc + part.instrument->getVoiceCount(); }) <= kSynthMaxVoices);
}

int Synth::getMaxVoiceCount(int part)
{
    int otherPartsVoiceCount = std::accumulate(parts.begin(),
                                               parts.end(),
                                               -parts[part].instrument->getVoiceCount(),
                                               [](int acc, const Part& part)
                                               { return acc + part.instrument->getVoiceCount(); });

    assert(parts[part].patch);
    return std::min(kSynthMaxVoices - otherPartsVoiceCount,
                    parts[part].patch->getMetadata().maxVoices);
}

void Synth::setInstrumentType(int partIdx, polysynth::InstrumentTypeId typeId)
{
    auto& part = parts[partIdx];
    if (part.instrumentTypeId != typeId)
    {
        part.instrumentTypeId = typeId;
        part.heard = -1; // TG-108: nothing to compare with
        setPatch(partIdx, patchStore->createPatch(*typeId), kInitPatchName);

        if (part.instrument->getVoiceCount() > getMaxVoiceCount(partIdx))
        {
            setVoiceCount(partIdx, getMaxVoiceCount(partIdx));
        }

        DISABLE_AUDIO_INTERRUPTS();
        part.instrument->assignPatch(part.patch);
        ENABLE_AUDIO_INTERRUPTS();
        if (!isPlugin(partIdx) && partIdx < twpsyn::kParts)
        {
            twpsyn::closePlugin(partIdx); // Twisted (CE-009): its voices are gone now, its memory is free for samples again
        }
    }
}

void Synth::setPatch(int part, std::shared_ptr<polysynth::Patch> patch, std::string name)
{
    parts[part].patch = std::move(patch);
    parts[part].patchName = std::move(name);

    //    updateCCDefaults(part);
}

std::string Synth::getInstrumentTypeName(int typeIdx)
{
    if (typeIdx == twpsyn::kSynthType)
    {
        return "PLUG";
    }
    return synth->getInstrumentName(*kSynthTypes.at(typeIdx));
}

int Synth::getInstrumentTypeIdx(int part)
{
    if (isPlugin(part))
    {
        return twpsyn::kSynthType;
    }
    auto it = std::ranges::find(kSynthTypes, parts[part].instrumentTypeId);
    assert(it != kSynthTypes.end());

    return std::distance(kSynthTypes.begin(), it);
}

int Synth::getSend(int part, int sendIdx)
{
    return midiAdapter->getTrackedCCValue(part, kFirstSendCC + sendIdx) * kSendMaxValue /
           polysynth::MidiEvent::Data::ControlChange::kMaxValue;
}

polysynth::Patch& Synth::getPatch(int part)
{
    return *parts[part].patch;
}

std::string Synth::getPatchName(int part)
{
    return parts[part].patchName;
}

// On its own, so that the deepest call chain does not get deeper
__attribute__((noinline)) std::string Synth::getPluginTitle(int part)
{
    const char* what = !twpsyn::isOpen(part) ? "no plugin" : twpsyn::stopped(part) != twpsyn::Stop::kNo ? "stopped" : pluginName(part);
    char text[32];
    snprintf(text, sizeof(text), "Synth %d (%s)", part + 1, what);
    return text;
}

std::string Synth::getSynthName(int part)
{
    assert(part < kSynthParts);
    if (isPlugin(part) && parts[part].instrument->getVoiceCount() > 0)
    {
        return getPluginTitle(part);
    }
    std::string synthName = parts[part].instrument->getVoiceCount() > 0
                              ? synth->getInstrumentName(*parts[part].instrumentTypeId)
                              : "Off";
    return fmt::format("Synth {} ({})", part + 1, synthName);
}

std::string Synth::getParamFullName(int part, int paramId)
{
    const auto& metadata = parts[part].patch->getMetadata();
    // The id can come from a macro modifier stored in a patch file.
    if (paramId < 0 || paramId >= std::ssize(metadata.params))
    {
        return "Empty";
    }
    const auto& paramName = !metadata.params[paramId].displayName.empty()
                              ? metadata.params[paramId].displayName
                              : "Empty";

    for (const auto& section : metadata.layoutFlat.sections)
    {
        for (const auto& element : section.elements)
        {
            if (element.id == paramId &&
                element.type ==
                  polysynth::Patch::Metadata::EditorLayout::EditorElement::Type::kParam)
            {
                return (section.shortName.empty() ? section.name : section.shortName) + ' ' +
                       paramName;
            }
        }
        for (const auto& subsection : section.subsections)
        {
            for (const auto& element : subsection.elements)
            {
                if (element.id == paramId &&
                    element.type ==
                      polysynth::Patch::Metadata::EditorLayout::EditorElement::Type::kParam)
                {
                    return section.name + '>' + subsection.name + ' ' + paramName;
                }
            }
        }
    }

    return paramName;
}

const char* Synth::getMacroKnobName(int macroId)
{
    return macroId < std::ssize(kMacroKnobNames) ? kMacroKnobNames[macroId] : nullptr;
}

void Synth::updateToSettings(const strMtValues& settings, bool resetAllVoices)
{
    if (resetAllVoices)
    {
        for (int part = 0; part < kSynthParts; part++)
        {
            setVoiceCount(part, 0);
        }
    }

    for (int part = 0; part < kSynthParts; part++)
    {
        setVoiceCount(part, settings.synthPart[part].voiceCount);
        setInstrumentType(part, typeIdOf(part, settings.synthPart[part].synthType));
        parts[part].patchName = settings.synthPart[part].patchName;
    }
}

#endif

void Synth::initSynthPartSettings(int part, SynthPartSettings& settings)
{
    settings = kDefaultSettings.at(part);

    initSynthPartMacrosValues(part, settings);

    snprintf(settings.patchName, std::size(settings.patchName), "%s", kInitPatchName);
}

void Synth::initSynthPartMacrosValues(int part, SynthPartSettings& settings)
{
    for (int macroIdx = 0; macroIdx < kSynthMacrosCount; macroIdx++)
    {
        initSynthPartMacroValue(part, macroIdx, settings);
    }
}

void Synth::initSynthPartMacroValue(int part, int macroIdx, SynthPartSettings& settings)
{
    const polysynth::Patch::Metadata& metadata = getPatch(part).getMetadata();
    settings.macroValue[macroIdx] = metadata.macros[macroIdx].bipolar ? kCCMidValue : kCCMinValue;
}

void Synth::validateSynthPartSettings(int part, SynthPartSettings& settings)
{

    bool anyMacroValueIsOurRange = false;
    for (auto macroValue : settings.macroValue)
    {
        if (isOutOfRange<int>(macroValue, 0, kCCMaxValue))
        {
            anyMacroValueIsOurRange = true;
            break;
        }
    }

    if ((settings.synthType != twpsyn::kSynthType &&
         isOutOfRange<int>(settings.synthType, 0, std::ssize(kSynthTypes) - 1)) ||
        isOutOfRange<int>(settings.voiceCount, 0, kSynthMaxVoices) ||
        isOutOfRange<float>(settings.gainDb, kGainSilence, kGainMax) ||
        isOutOfRange<float>(settings.panning, -kPanningMax, kPanningMax) ||
        isOutOfRange<float>(settings.reverbSend, 0, kSendMaxValue) ||
        isOutOfRange<float>(settings.delaySend, 0, kSendMaxValue) || anyMacroValueIsOurRange)
    {
        initSynthPartSettings(part, settings);
    }
}

void Synth::triggerTestNote(int part, int note, bool noteOn)
{
    DISABLE_AUDIO_INTERRUPTS();
    if (noteOn)
    {
        midiAdapter->sendNoteOn(note, 100, part + 1);
    }
    else
    {
        midiAdapter->sendNoteOff(note, 100, part + 1);
    }

    ENABLE_AUDIO_INTERRUPTS();
}

void Synth::copyWorkspacePatches(const char* sourceProjectPath, const char* destinationProjectPath)
{
    for (int part = 0; part < kSynthParts; part++)
    {
        std::string srcFile =
          fmt::format("{}\\{}{}", sourceProjectPath, part, polysynth::PatchStore::kFileExtension);
        std::string dstFile = fmt::format(
          "{}\\{}{}", destinationProjectPath, part, polysynth::PatchStore::kFileExtension);
        cFileTransfer::copyFile(filesystem, srcFile.c_str(), dstFile.c_str());
    }
    twpsyn::PluginParts::copy(filesystem, sourceProjectPath, destinationProjectPath);
}

// ---- Twisted (CE-009): plugins ----

polysynth::InstrumentTypeId Synth::typeIdOf(int part, int synthType)
{
    return synthType == twpsyn::kSynthType ? static_cast<polysynth::InstrumentTypeId>(twpsyn::kFirstTypeId + part)
                                           : kSynthTypes.at(synthType);
}

int Synth::rowOf(int synthType) { return synthType == twpsyn::kSynthType ? kModelRows - 1 : synthType; }
int Synth::synthTypeOfRow(int row) { return row == kModelRows - 1 ? twpsyn::kSynthType : row; }

bool Synth::isPlugin(int part) const
{
    return *parts[part].instrumentTypeId >= twpsyn::kFirstTypeId && *parts[part].instrumentTypeId < twpsyn::kFirstTypeId + twpsyn::kParts;
}

// The part's voices must be gone before its plugin: a built-in synth takes the place
void Synth::closePluginOf(int part)
{
    if (!twpsyn::isOpen(part))
        return;
    if (isPlugin(part))
        setInstrumentType(part, kSynthTypes[0]);
}

void Synth::leavePlugin(int part)
{
    if (pluginParts.file(part)[0] == '\0')
        return;
    pluginParts.clear(part);
    pluginParts.write(filesystem, kWorkspaceFolder);
}

void Synth::releasePlugins()
{
    for (int part = 0; part < twpsyn::kParts; part++)
        closePluginOf(part);
}

int Synth::openProjectPlugins(strMtValues& settings)
{
    releasePlugins();
    pluginParts.read(filesystem, kWorkspaceFolder);
    int missing = pluginVersions = 0;
    heldBack = false;
    for (int part = 0; part < twpsyn::kParts; part++)
    {
        // The project file says kStandIn, which all firmware knows. If older firmware has saved the project since, with
        // that or another synth, the part's patch is no plugin's any more
        // The patch counts: without the name it is a plugin that is not known, silent and kept
        const bool named = pluginParts.file(part)[0] != '\0';
        if (settings.synthPart[part].synthType != twpsyn::kStandIn)
        {
            leavePlugin(part);
            continue;
        }
        const auto patchOf = patchStoreWorkspace->loadPatchInstrumentType(fmt::format("{}", part));
        const bool ofPlugin = patchOf ? **patchOf >= twpsyn::kFirstTypeId && **patchOf < twpsyn::kFirstTypeId + twpsyn::kParts : named;
        if (!ofPlugin)
        {
            leavePlugin(part);
            continue;
        }
        settings.synthPart[part].synthType = twpsyn::kSynthType;
        if (isPlugin(part)) // a silent one from the project before: made anew with the plugin's parameters
            setInstrumentType(part, kSynthTypes[0]);
        char path[kMaxFilePathLen + 1];
        const auto fit = pluginParts.locate(filesystem, part, path, sizeof(path));
        bool plays = fit == twpsyn::PluginParts::Fit::kSame || fit == twpsyn::PluginParts::Fit::kOther;
        plays = plays && trial.isTestCard(filesystem);
        if (plays && !trial.mayLoad(filesystem, pluginParts.file(part)))
        {
            heldBack = true;
            plays = false;
        }
        plays = plays && trial.begin(filesystem, pluginParts.file(part)) && twpsyn::openPlugin(part, path) == twpsyn::Result::kOk;
        if (plays && strcmp(twpsyn::info(part).name, pluginParts.code(part)) != 0) // another plugin has its name: silent, never another sound
        {
            twpsyn::closePlugin(part);
            plays = false;
        }
        missing += !plays;
        pluginVersions += plays && fit == twpsyn::PluginParts::Fit::kOther;
    }
    return missing;
}

twpsyn::Result Synth::choosePlugin(int part, const char* path)
{
    const char* const slash = strrchr(path, '/');
    const char* const name = slash != nullptr ? slash + 1 : path;
    if (!trial.isTestCard(filesystem))
        return twpsyn::Result::kRefused;
    trial.allow(filesystem, name);
    if (!trial.begin(filesystem, name))
        return twpsyn::Result::kReadError;
    twpsyn::Info info;
    twpsyn::Result r = twpsyn::measure(path, info);
    const uint32_t returned = twpsyn::isOpen(part) ? twpsyn::info(part).bytes : 0;
    if (r == twpsyn::Result::kOk && info.bytes > twpsyn::sampleMemoryFree() + returned)
        r = twpsyn::Result::kNoMemory;
    if (r != twpsyn::Result::kOk)
        return r;

    const bool had = twpsyn::isOpen(part);
    if (had)
        savePatchToWorkspace(part);
    closePluginOf(part);
    if (isPlugin(part))
        setInstrumentType(part, kSynthTypes[0]);
    r = twpsyn::openPlugin(part, path);
    if (r == twpsyn::Result::kOk)
    {
        pluginParts.set(part, name, twpsyn::info(part).name, filesystem, path);
        pluginParts.write(filesystem, kWorkspaceFolder);
    }
    else if (had)
    {
        char before[kMaxFilePathLen + 1];
        if (twpsyn::PluginParts::find(filesystem, pluginParts.file(part), before, sizeof(before)))
            twpsyn::openPlugin(part, before);
    }
    setInstrumentType(part, typeIdOf(part, twpsyn::kSynthType));
    if (r == twpsyn::Result::kOk)
        initPatch(part);
    else if (had)
        loadPatchFromWorkspace(part);
    return r;
}

// A patch from another version of the plugin, or a damaged one: values that the plugin doesn't know become its defaults
void Synth::sanitizePluginPatch(int part)
{
    if (!isPlugin(part) || !twpsyn::isOpen(part))
        return;
    polysynth::Patch& patch = *parts[part].patch;
    const auto& params = patch.getMetadata().params;
    for (int i = 0; i < std::ssize(params); i++)
    {
        const auto value = patch.getParamValue(i);
        if (value.has_value() && !(*value >= params[i].minValue && *value <= params[i].maxValue))
        {
            DISABLE_AUDIO_INTERRUPTS();
            patch.setParamValue(i, params[i].defaultValue, polysynth::Patch::ParamChangeSource{});
            ENABLE_AUDIO_INTERRUPTS();
        }
    }
}

bool Synth::isAnyPatchDirty()
{
    for (int part = 0; part < kSynthParts; part++)
    {
        if (parts[part].patchDirty)
        {
            return true;
        }
    }
    return false;
}

#endif
