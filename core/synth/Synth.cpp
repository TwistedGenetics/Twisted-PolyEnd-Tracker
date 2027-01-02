#ifdef FEATURE_SYNTH

#include "ProjectSoundsService.h"
#include "AutoBackupService.h"
#include "PatternStore.h"
#include "PresetMorph.h"
#include "engines/CraftyLibrary.h"
#include "engines/PresetOffsets.h"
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

    return patchStore->listPatchesByType(*parts[part].instrumentTypeId);
}

bool Synth::loadPatch(int part, const char* name)
{
    assert(part < kSynthParts);

    if (patchStore->loadPatch(name, *parts[part].patch, true))
    {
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

bool Synth::keepFrozen(int part, const char* name)
{
    assert(part < kSynthParts);
    return patchStoreWorkspace->savePatch(name, *parts[part].patch) && patchStoreWorkspace->loadPatchInstrumentType(name) == parts[part].instrumentTypeId;
}

bool Synth::isAsFrozen(int part, const char* name)
{
    constexpr char kNow[] = "patterns/frozen_now";
    const auto file = [](const char* n) { return fmt::format("{}/{}{}", kWorkspaceFolder, n, polysynth::PatchStore::kFileExtension); };
    const bool same = patchStoreWorkspace->savePatch(kNow, *parts[part].patch) && PatternStore::sameFile(filesystem, file(kNow).c_str(), file(name).c_str());
    filesystem->remove(file(kNow).c_str());
    return same;
}

bool Synth::restoreFrozen(int part, const char* name)
{
    const auto type = patchStoreWorkspace->loadPatchInstrumentType(name);
    if (!type || std::ranges::find(kSynthTypes, *type) == kSynthTypes.end())
        return false;
    savePatchToWorkspace(part); // what the project wrote down of the sound before is finished with that
    setInstrumentType(part, *type);
    const bool ok = patchStoreWorkspace->loadPatch(name, *parts[part].patch, true);
    parts[part].patchDirty = true;
    return ok;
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

    if (!patchStoreWorkspace->loadPatch(fmt::format("{}", part), *parts[part].patch, true))
    {
        if (!loadPatch(part, parts[part].patchName.c_str()))
        {
            initPatch(part);
            fileLoaded = false;
        }
    }

    parts[part].patchDirty = false;
    return fileLoaded;
}

bool Synth::isComparing(int part)
{
    const Part& p = parts[part];
    return p.heard >= 0 && patchStoreWorkspace->loadPatchInstrumentType(fmt::format("{}{}", p.heard == 0 ? 'B' : 'A', part)) == p.instrumentTypeId;
}

static void valuesOf(const polysynth::Patch& patch, std::vector<float>& to)
{
    to.resize(patch.getMetadata().params.size());
    for (size_t i = 0; i < to.size(); i++)
    {
        const auto v = patch.getParamValue(i);
        to[i] = v.has_value() ? static_cast<float>(*v) : std::nanf("");
    }
}

bool Synth::morph(int part, SynthPartSettings& settings, int by)
{
    Part& p = parts[part];
    if (!isComparing(part))
        return false;
    auto& [a, b] = *p.compared;
    if (p.morphed < 0)
    {
        if (p.heard == 1) // as it is now: it may have changed since
        {
            if (!patchStoreWorkspace->savePatch(fmt::format("{}{}", 'B', part), *p.patch))
                return false;
            b.name = p.patchName;
            std::copy(std::begin(settings.macroValue), std::end(settings.macroValue), std::begin(b.macros));
            valuesOf(*p.patch, b.values);
        }
        else
        {
            if (!patchStoreWorkspace->savePatch(fmt::format("{}{}", 'A', part), *p.patch))
                return false;
            std::copy(std::begin(settings.macroValue), std::end(settings.macroValue), std::begin(a.macros));
            valuesOf(*p.patch, a.values);
        }
        p.morphed = p.heard == 1 ? 100 : 0;
    }
    const auto& params = p.patch->getMetadata().params;
    if (a.values.size() != params.size() || b.values.size() != params.size())
    {
        p.morphed = -1;
        return false;
    }
    const int was = p.morphed;
    p.morphed = static_cast<int8_t>(std::clamp(was + by, 0, 100));
    const float t = p.morphed / 100.0f;
    // Knobs that count from the preset go from what A plays to what B plays; in the middle the preset changes over under them
    const auto whole = [](float x) { return std::isnan(x) ? 0.0f : x; };
    const int presetA = static_cast<int>(std::lround(whole(a.values[0]))), presetB = static_cast<int>(std::lround(whole(b.values[0])));
    twisted_offsets::Base from, to;
    bool betweenPresets = false;
    for (size_t i = 1; i < params.size() && presetA != presetB && !betweenPresets; i++)
        betweenPresets = twisted_offsets::baseOf(p.instrumentTypeId, presetA, i, from);
    if (betweenPresets && p.instrumentTypeId == polysynth::InstrumentTypeId::kCraftySynth)
        crafty_library::morph(*p.patch, a.values.data(), b.values.data(), t);
    else if (betweenPresets)
    {
        std::vector<float> all(params.size());
        for (size_t i = 0; i < params.size(); i++)
        {
            all[i] = twisted_morph::between(a.values[i], b.values[i], t, params[i].isEnum, params[i].minValue, params[i].maxValue);
            if (t > 0.0f && t < 1.0f && twisted_offsets::baseOf(p.instrumentTypeId, presetA, i, from) && twisted_offsets::baseOf(p.instrumentTypeId, presetB, i, to))
            {
                const int x = from.with(whole(a.values[i])), y = to.with(whole(b.values[i]));
                all[i] = static_cast<float>(std::lround(static_cast<float>(x) + static_cast<float>(y - x) * t) - (t < 0.5f ? from : to).value);
            }
        }
        DISABLE_AUDIO_INTERRUPTS(); // the preset first, and all of them at once
        p.patch->startBatchUpdate();
        for (size_t i = 0; i < params.size(); i++)
            p.patch->setParamValue(i, std::isnan(all[i]) ? polysynth::Patch::optional_paramvalue_t() : polysynth::Patch::optional_paramvalue_t(all[i]),
                                   polysynth::Patch::ParamChangeSource::kKnob);
        p.patch->finishBatchUpdate();
        ENABLE_AUDIO_INTERRUPTS();
    }
    for (size_t i = 0; !betweenPresets && i < params.size(); i++)
    {
        const float x = twisted_morph::between(a.values[i], b.values[i], t, params[i].isEnum, params[i].minValue, params[i].maxValue);
        const auto now = p.patch->getParamValue(i);
        if (std::isnan(x) ? !now.has_value() : now.has_value() && static_cast<float>(*now) == x)
            continue;
        DISABLE_AUDIO_INTERRUPTS(); // one at a time: the audio is not held for all of them
        if (std::isnan(x))
            p.patch->setParamValue(i, std::nullopt, polysynth::Patch::ParamChangeSource::kKnob);
        else
            p.patch->setParamValue(i, x, polysynth::Patch::ParamChangeSource::kKnob);
        ENABLE_AUDIO_INTERRUPTS();
    }
    for (int i = 0; i < kSynthMacrosCount; i++)
        settings.macroValue[i] = static_cast<uint8_t>(std::lround(a.macros[i] + (b.macros[i] - a.macros[i]) * t));
    p.patchDirty = true;
    return true;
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
        valuesOf(*p.patch, (*p.compared)[which].values);
        return true;
    };
    if (keep || !isComparing(part)) // also after another project or another model
    {
        p.heard = p.morphed = -1;
        if (p.compared == nullptr)
            p.compared = std::make_unique<std::array<Part::Other, 2>>();
        if (!remember(0))
            return Compare::kNotSaved;
        p.heard = 1;
        return Compare::kKept;
    }
    const int other = 1 - p.heard;
    if (p.morphed < 0 && !remember(p.heard)) // a sound in between is neither of them: Keep As A keeps it
        return Compare::kNotSaved;
    p.morphed = -1;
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
    return synth->getInstrumentName(*kSynthTypes.at(typeIdx));
}

int Synth::getInstrumentTypeIdx(int part)
{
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

std::string Synth::getSynthName(int part)
{
    assert(part < kSynthParts);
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
        setInstrumentType(part, kSynthTypes.at(settings.synthPart[part].synthType));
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

    if (isOutOfRange<int>(settings.synthType, 0, std::ssize(kSynthTypes) - 1) ||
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

bool Synth::copyWorkspacePatches(const char* sourceProjectPath, const char* destinationProjectPath)
{
    bool all = true;
    for (int part = 0; part < kSynthParts; part++)
    {
        std::string srcFile =
          fmt::format("{}\\{}{}", sourceProjectPath, part, polysynth::PatchStore::kFileExtension);
        std::string dstFile = fmt::format(
          "{}\\{}{}", destinationProjectPath, part, polysynth::PatchStore::kFileExtension);
        all &= cFileTransfer::copyFile(filesystem, srcFile.c_str(), dstFile.c_str()) || !filesystem->exists(srcFile.c_str());
    }
    return all;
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
