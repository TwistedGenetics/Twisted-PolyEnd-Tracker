#include "config.h"
#ifdef FEATURE_SYNTH

#include "PluginFence.h"
#include "PluginGuard.h"
#include "PluginCheck.h"
#include "PluginMemory.h"
#include "PolySynth/config.h"
#include "PolySynth/sdk/InstrumentTypeRegistry.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include "PsynEngine.h"
#include "fileManager.h"
#include "interruptsControl.h"
#include "mtSampleEditorEngine.h"
#include "mtStructs.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>

extern int16_t externalRamSampleMemory[];
extern int16_t* externalRamEffectsBuff;
extern uint8_t externalRamScratchBuff[];

#if defined(__arm__)
// Not weak: a firmware without them must not link
extern "C" void twSysTickBody(uint32_t* frame); // TimeControl.cpp
extern "C" bool twWatchdog(bool on);            // a restart if the 1 ms interrupt itself stops
#endif

// Plugins without fence, stacks and watchdog: only in a computer test that asks for it by this name, never in a firmware
#ifdef TW_PSYN_UNPROTECTED_TEST
#ifndef TW_PSYN_CYCLES // the emulator's clock; the firmware has its own
#error "TW_PSYN_UNPROTECTED_TEST is for the computer tests only"
#endif
static constexpr bool kUnprotected = true;
#else
static constexpr bool kUnprotected = false;
#endif

namespace twpsyn
{
using polysynth::MidiEvent;
using polysynth::Patch;
using Metadata = Patch::Metadata;

static constexpr int kMaxParams = 256;
// Seen while playing: up to 832 bytes for a moment (tools/psyn/run_cost.sh)
static constexpr uint32_t kSpare = 4096;
static constexpr int kBlock = 128, kOuts = 4; // left, right, two sends
static constexpr uint32_t kSoundBytes = kBlock * kOuts * sizeof(float);

struct Slot
{
    Plugin plugin;
    Arena arena;
    Info info;
    std::bitset<kMaxParams> choice; // parameters that only take whole numbers
    polysynth::InstrumentType* type;
    int piece;
    int voices;
    uint32_t room, roomBytes;  // where its code and data lie
    float* sound;              // at the end of its room: what it writes for a block, as it can't write into our buffers
    FenceRegions fence;        // everything outside the room is read-only while its code runs
    volatile Stop stopped;     // cut off or switched off: silent until it is closed
    bool told;                 // the message about it was given (main loop only)
    uint32_t windowStart, busy; // processor cycles, for the load
    uint8_t load, tooHigh;     // percent of the time, windows in a row over the limit
    uint32_t inWindow;         // cycles since the last window of all the audio began
    CallTimes times;
};
__NOINIT(EXTERNAL_RAM) alignas(Slot) static uint8_t slotMemory[sizeof(Slot) * (kParts + 1)]; // the last one is for measure()
static bool slotsReady = false;
static constexpr int kTrial = kParts;
static PluginMemory pluginMemory(SAMPLE_MEMORY_SIZE);
static FenceCheck fenceCheck;
static bool fenceTried = false, somethingNew = false, wasPlaying = false;
static struct { uint32_t blocks, late, full; } blocksSeen;
static Slot* current = nullptr; // whose code runs: for the memory it asks for. Saved and restored by every call

static Slot& slot(int i)
{
    if (!slotsReady) // no constructor may write to external RAM before main (IR-013)
    {
        for (int k = 0; k <= kParts; k++)
        {
            Slot* s = new (slotMemory + k * sizeof(Slot)) Slot{};
            s->piece = -1;
        }
        slotsReady = true;
    }
    return *reinterpret_cast<Slot*>(slotMemory + i * sizeof(Slot));
}

struct Running
{
    Slot* before;
    explicit Running(Slot& s) : before(current) { current = &s; }
    ~Running() { current = before; }
};

static uint32_t cycles()
{
#if defined(TW_PSYN_CYCLES) // the emulator has no cycle counter
    return TW_PSYN_CYCLES;
#elif defined(__arm__)
    return *reinterpret_cast<volatile uint32_t*>(0xE0001004u); // DWT->CYCCNT
#else
    return 0;
#endif
}

static bool inInterrupt()
{
#if defined(__arm__)
    uint32_t n;
    __asm volatile("mrs %0, ipsr" : "=r"(n));
    return n != 0;
#else
    return false;
#endif
}

// A plugin that comes back each time but is too slow would starve the rest of the Tracker just the same. Over a tenth of
// a second it may use kMaxLoad of the processor; three such windows in a row and it is switched off.
static constexpr uint32_t kWindow = 72'000'000; // cycles at 720 MHz: 0.1 s
static constexpr uint32_t kMaxLoad = 60;        // percent
static void countLoad(Slot& s, uint32_t from)
{
    const uint32_t now = cycles();
    s.busy += now - from;
    const uint32_t window = now - s.windowStart;
    if (window < kWindow)
        return;
    const uint32_t percent = window < 2 * kWindow ? s.busy / (window / 100u) : 0; // a longer gap: it was not playing
    s.load = (uint8_t)(percent > 100 ? 100 : percent);
    s.tooHigh = percent > kMaxLoad ? s.tooHigh + 1 : 0;
    if (s.tooHigh >= 3)
        s.stopped = Stop::kTooSlow;
    s.busy = 0;
    s.windowStart = now;
}

// All plugins and the rest of the audio together. Written by the audio interrupt only
static uint32_t blockBusy = 0;                              // cycles in plugins since the last block's end
static uint32_t blockLimit = 2'089'796u / 100u * kBlockShare; // 128 samples at 720 MHz, until the first block has told
static uint32_t skipped = 0;                                // calls that were left out in this block
static struct
{
    uint64_t took, lasts;
    uint32_t blocks, late;
    int tooHigh;
} audioWindow;

static bool blockIsFull()
{
    if (!inInterrupt() || blockBusy < blockLimit)
        return false;
    skipped++;
    return true;
}

void audioBlock(uint32_t took, uint32_t lasts)
{
    auto& w = audioWindow;
    bool any = false;
    for (int i = 0; i < kParts; i++)
        any |= isOpen(i) && slot(i).stopped == Stop::kNo;
    const bool full = skipped > 0;
    blockBusy = skipped = 0;
    blockLimit = lasts / 100u * kBlockShare;
    if (!any || lasts == 0)
    {
        w = {};
        return;
    }
    w.took += took;
    w.lasts += lasts;
    blocksSeen.blocks++;
    blocksSeen.late += took > lasts;
    blocksSeen.full += full;
    w.late += took > lasts || full; // the block was not ready in time, or only because something was left out
    if (++w.blocks < 35) // a tenth of a second
        return;
    const bool high = w.took * 100u > w.lasts * 90u || w.late * 10u > w.blocks;
    const uint32_t little = (uint32_t)(w.lasts / 20u); // 5 %
    Slot* most = nullptr;
    for (int i = 0; i < kParts; i++)
    {
        Slot& s = slot(i);
        if (isOpen(i) && s.stopped == Stop::kNo && s.inWindow >= little && (most == nullptr || s.inWindow > most->inWindow))
            most = &s;
    }
    for (int i = 0; i < kParts; i++)
        slot(i).inWindow = 0;
    const int times = high ? w.tooHigh + 1 : 0;
    w = {};
    w.tooHigh = times;
    if (times < 3)
        return;
    w.tooHigh = 0; // the next one, if it is still too much, has its own three windows
    if (most != nullptr) // else the plugins are not the reason
        most->stopped = Stop::kOverload;
}

// Every call into a plugin goes through here. false: it was not made, or it did not come back
// Inside f nothing of ours may be written, not even a variable of the function that calls: see tell()
template<class T> static void tell(T& to, T answer) // the plugin has nothing more to do in this call
{
    fenceOpen();
    to = answer;
}
static bool watching = false; // the watchdog has been switched on, and has said that it is
static bool mayRun() { return kUnprotected || (watching && fenceReady() && fenceCheck.good()); }

template<class F> static bool call(Slot& s, F&& f, bool brief = false)
{
    if (s.stopped != Stop::kNo)
        return false;
    const Running run(s);
    const bool audio = inInterrupt();
    const uint32_t from = cycles();
    Guard guard;
    guard.from = s.room;
    guard.bytes = s.roomBytes;
    guard.left = audio ? kAudioLimitMs : kLoopLimitMs;
    if (!mayRun())
    {
        s.stopped = Stop::kHung;
        return false;
    }
    guard.ownCode = kUnprotected;
    guard.fence = fenceReady() ? &s.fence : nullptr;
    guard.brief = brief;
    if (guard.fence != nullptr)
    {
        guard.gate = s.room + (audio ? kAudioStack : kStacks);
        guard.top = guard.gate - kGateBytes;
    }
    if (guardedCall(guard, [](void* p) { (*static_cast<std::remove_reference_t<F>*>(p))(); }, &f))
    {
        if (audio)
        {
            const uint32_t took = cycles() - from;
            blockBusy += took;
            s.inWindow += took;
            if (!brief)
                s.times.add(took);
            countLoad(s, from);
        }
        return true;
    }
    if (audio)
        blockBusy += cycles() - from;
    s.times.cut++;
    s.stopped = Stop::kHung; // never called again, so it can't hang twice
    return false;
}

// ---- the services a plugin may call ------------------------------------------------------------------------------

// All of them write our own variables, and some need more stack than a plugin has: each opens the fence and works on our stack
static void* slotAlloc(size_t bytes, size_t)
{
    return onOurs<void*>([&]() -> void*
    {
        const AudioHold hold; // a plugin asks from the audio interrupt too
        return current != nullptr ? current->arena.alloc(bytes) : nullptr;
    });
}
static void slotFree(void* p)
{
    return onOurs<void>([&]() -> void
    {
        const AudioHold hold;
        if (current != nullptr)
            current->arena.free(p);
    });
}

// With the fence open a plugin's wrong address would be written by us
static bool insideRoom(const float* out)
{
    const uint32_t at = (uint32_t)reinterpret_cast<uintptr_t>(out);
    if (!fenceReady() || current == nullptr)
        return true;
    return at % 4u == 0 && at - current->room < current->roomBytes - 3u;
}
static bool give(Patch::optional_paramvalue_t v, int id, float* out)
{
    if (!v.has_value())
        return false;
    *out = current != nullptr && id < kMaxParams && current->choice[id] ? std::round(*v) : *v;
    return true;
}
static bool getValue(const void* patch, int id, float* out)
{
    return onOurs<bool>([&]() -> bool
    {
        if (!insideRoom(out))
            return false;
        return patch != nullptr && out != nullptr && id >= 0 && give(static_cast<const Patch*>(patch)->getParamValue(id), id, out);
    });
}
static bool getFinalValue(const void* patch, int id, float* out)
{
    return onOurs<bool>([&]() -> bool
    {
        if (!insideRoom(out))
            return false;
        return patch != nullptr && out != nullptr && id >= 0 && give(static_cast<const Patch*>(patch)->getParamFinalValue(id), id, out);
    });
}
static void setValue(void* patch, int id, bool has, float value, int source)
{
    return onOurs<void>([&]() -> void
    {
        if (patch != nullptr && id >= 0)
            static_cast<Patch*>(patch)->setParamValue(id, has ? Patch::optional_paramvalue_t(value) : std::nullopt,
                                                      static_cast<Patch::ParamChangeSource>(source));
    });
}

struct Builder
{
    Metadata& metadata;
    int slotIdx;
    std::array<Metadata::Macro, polysynth::kMacroCount> macros{};
    bool hasMacros = false;
};
// A plugin fills its own parameter tables only when it is given a builder: this one is given when nobody wants the description
static char tablesOnly;
static Builder* wanted(void* b) { return b == &tablesOnly ? nullptr : static_cast<Builder*>(b); }
static const char* text(const char* s) { return s != nullptr ? s : ""; }

static void metaInfo(void* b, int channels, bool macrosAffectCc, bool aux, int maxVoices)
{
    return onOurs<void>([&]() -> void
    {
        if (wanted(b) == nullptr)
            return;
        Metadata& m = static_cast<Builder*>(b)->metadata;
        m.outputChannels = static_cast<Metadata::OutputChannels>(std::clamp(channels, 0, 2));
        m.macrosAffectParamCC = macrosAffectCc;
        m.rendersAuxSends = aux;
        if (maxVoices > 0)
            m.maxVoices = std::min(m.maxVoices, maxVoices);
    });
}
static void metaCount(void* b, int count)
{
    return onOurs<void>([&]() -> void
    {
        if (wanted(b) != nullptr && count >= 0 && count <= kMaxParams)
            static_cast<Builder*>(b)->metadata.params.resize(count);
    });
}
static void metaParam(void* b, int id, const PsynParamDesc* d)
{
    return onOurs<void>([&]() -> void
    {
        if (d == nullptr || id < 0 || id >= kMaxParams)
            return;
        if (current != nullptr)
            current->choice[id] = d->is_enum != 0;
        if (wanted(b) == nullptr)
            return;
        Builder& builder = *static_cast<Builder*>(b);
        if (id >= std::ssize(builder.metadata.params))
            builder.metadata.params.resize(id + 1);
        auto& p = builder.metadata.params[id];
        p.displayName = text(d->display_name);
        p.defaultValue = d->has_default ? Patch::optional_paramvalue_t(d->default_value) : std::nullopt;
        p.minValue = d->min_value;
        p.maxValue = d->max_value;
        p.editCurve = static_cast<Metadata::Param::Curve>(std::min<int>(d->curve, 3));
        p.macroOperation = static_cast<Metadata::Param::MacroOperation>(std::min<int>(d->macro_op, 1));
        p.isEnum = d->is_enum != 0;
        if (d->midi_cc != 0xFFu)
            p.midiCC = d->midi_cc;
        p.invalidatesOtherMetadata = d->invalidates_metadata != 0;
        p.valueFormatter = [slotIdx = builder.slotIdx, id](const Patch& patch, Patch::paramvalue_t value) -> std::string
        {
            Slot& s = slot(slotIdx);
            if (s.plugin.api == nullptr || s.plugin.api->format_param == nullptr)
                return {};
            char buffer[32]{};
            int n = 0;
            auto format = [&]
            {
                char its[sizeof(buffer)]{}; // on its own stack
                const int length = s.plugin.api->format_param(&patch, id, value, its, sizeof(its));
                fenceOpen();
                memcpy(buffer, its, sizeof(buffer));
                n = length;
            };
            return call(s, format) && n > 0 ? std::string(buffer, strnlen(buffer, sizeof(buffer) - 1)) : std::string{};
        };
    });
}
static void metaSample(void*, const PsynSampleSlotDesc*) {} // plugins that need samples are refused, see count()

static Metadata::EditorLayout::EditorSection section(const char* name, const char* shortName, const PsynLayoutElement* e, int count)
{
    using Element = Metadata::EditorLayout::EditorElement;
    Metadata::EditorLayout::EditorSection s{ .name = text(name), .shortName = text(shortName != nullptr ? shortName : name) };
    for (int i = 0; e != nullptr && i < count; i++)
        s.elements.push_back({ .type = static_cast<Element::Type>(std::min<int>(e[i].type, 2)), .id = e[i].id });
    return s;
}
static void metaFlat(void* b, const char* name, const char* shortName, const PsynLayoutElement* e, int count)
{
    return onOurs<void>([&]() -> void
    {
        if (wanted(b) != nullptr)
            static_cast<Builder*>(b)->metadata.layoutFlat.sections.push_back(section(name, shortName, e, count));
    });
}
static int meta33(void*, const char*, const char*, const PsynLayoutElement*, int) { return 0; } // the Tracker shows the flat layout
static void meta33Sub(void*, int, const char*, const PsynLayoutElement*, int) {}
static void metaMacro(void* b, int idx, const PsynMacroDesc* d)
{
    return onOurs<void>([&]() -> void
    {
        if (wanted(b) == nullptr || d == nullptr || idx < 0 || idx >= (int)polysynth::kMacroCount)
            return;
        Builder& builder = *static_cast<Builder*>(b);
        builder.hasMacros = true;
        auto& m = builder.macros[idx];
        m.displayName = text(d->display_name);
        m.bipolar = d->bipolar != 0;
        m.modifiers.clear();
        for (int i = 0; i < std::min<int>(d->modifier_count, 8); i++)
            if (d->modifiers[i].param_id >= 0)
                m.modifiers.push_back({ .paramId = d->modifiers[i].param_id, .amount = d->modifiers[i].amount });
    });
}

// No card access from a plugin in the prototype: it could come from the audio interrupt
static const PsynHostApi hostApi = {
    .api_version = PSYN_API_VERSION,
    .sample_rate = 44100.0f,
    .block_size = 128,
    .slot_alloc = slotAlloc,
    .slot_free = slotFree,
    .patch_get_param_value = getValue,
    .patch_get_param_final_value = getFinalValue,
    .patch_set_param_value = setValue,
    .patch_get_sample = [](const void*, int, PsynSampleData*) { return false; },
    .meta_set_info = metaInfo,
    .meta_set_param_count = metaCount,
    .meta_set_param = metaParam,
    .meta_add_sample_slot = metaSample,
    .meta_add_flat_section = metaFlat,
    .meta_add_33_section = meta33,
    .meta_add_33_subsection = meta33Sub,
    .meta_set_default_macro = metaMacro,
    .read_file = [](const char*, void*, uint32_t) -> int32_t { return -1; },
    .write_file = [](const char*, const void*, uint32_t) -> int32_t { return -1; },
    .load_wav_file = [](const char*, int16_t**, uint32_t*, uint8_t*, uint32_t*) { return false; },
    .free_wav_file = [](int16_t*) {},
};
static_assert(polysynth::kAudioBufferSize == 128);

// ---- loading ------------------------------------------------------------------------------------------------------

struct OpenFile
{
    FileSystem* card;
    FileSystem::FileHandle handle;
};
static Result loadInto(Slot& s, const char* path, void* room, uint32_t roomBytes)
{
    FileSystem* card = newFileManager.getFileSystem();
    if (card == nullptr)
        return Result::kReadError;
    auto [isOpen, handle] = card->openFile(path, FileSystem::FileOpenMode::kRead);
    if (!isOpen)
        return Result::kReadError;
    OpenFile file{ card, handle };
    const Source source{ [](void* f, void* to, uint32_t bytes) -> int32_t
                         {
                             auto& o = *static_cast<OpenFile*>(f);
                             return o.card->readFile(to, bytes, o.handle);
                         },
                         &file, (uint32_t)card->getFileSize(handle) };
    const uint32_t stacks = fenceReady() ? kStacks : 0;
    s.arena.init(static_cast<uint8_t*>(room) + stacks, roomBytes - stacks - kSoundBytes);
    s.room = (uint32_t)reinterpret_cast<uintptr_t>(room);
    s.roomBytes = roomBytes;
    s.sound = reinterpret_cast<float*>(static_cast<uint8_t*>(room) + roomBytes - kSoundBytes);
    // no protection, no plugin: also if the stacks would not lie in the room
    if (fenceReady() && (!fenceFor(s.fence, s.room, roomBytes) || !fenceReads(s.fence) || roomBytes < 2 * kStacks))
    {
        card->closeFile(handle);
        return Result::kNoMemory;
    }
    s.stopped = Stop::kNo;
    s.told = false;
    s.busy = s.load = s.tooHigh = s.inWindow = 0;
    s.windowStart = cycles();
    s.choice.reset();
    s.times = {};
    s.voices = 0;
    PsynHeader header;
    Result r = readHeader(source, header);
    if (r == Result::kOk && (header.flags & PSYN_FLAG_HAS_SAMPLE_SLOTS) != 0)
        r = Result::kRefused; // needs its own sample store: not in the prototype
    if (r == Result::kOk)
    {
        const Inside inside{ [](void* slot, void (*f)(void*), void* argument) { return call(*static_cast<Slot*>(slot), [&] { f(argument); }); }, &s };
        r = load(source, header, s.arena, hostApi, s.plugin, &inside);
        const bool back = r != Result::kOk || call(s, [&] { s.plugin.api->create_metadata(nullptr, &tablesOnly); }); // its voices need them
        if (!back)
        {
            s.plugin = {};
            r = Result::kRefused;
        }
        if (r == Result::kOk)
        {
            snprintf(s.info.name, sizeof(s.info.name), "%.8s", header.code_name);
            snprintf(s.info.title, sizeof(s.info.title), "%.24s", header.display_name);
            s.info.voices = header.max_voices;
        }
    }
    card->closeFile(handle);
    return r;
}

// All its voices at once, and away again: a voice must never be missing later
static Result tryVoices(Slot& s)
{
    bool all = true;
    const bool back = call(s, [&]
                           {
                               void* voices[8]{};
                               bool good = true;
                               for (int i = 0; i < s.info.voices && good; i++)
                                   good = (voices[i] = s.plugin.api->create_voice(i)) != nullptr;
                               for (void* v : voices)
                                   if (v != nullptr)
                                       s.plugin.api->destroy_voice(v);
                               tell(all, good);
                           });
    return !back ? Result::kRefused : all ? Result::kOk : Result::kNoMemory;
}

static bool watched(bool on) // before the first instruction of a plugin runs, until the last one is closed
{
    bool good = kUnprotected;
#if defined(__arm__)
    if (!kUnprotected)
        good = twWatchdog(on);
#endif
    watching = on && good;
    return good;
}

Result measure(const char* path, Info& info)
{
    struct Watched
    {
        const bool good = watched(true);
        ~Watched() { (void)watched(pluginMemory.taken() != 0); }
    } const watch;
    if (!watch.good || !scratchIsFree())
        return Result::kRefused;
    Slot& s = slot(kTrial);
    const uint32_t skip = (0u - (uint32_t)reinterpret_cast<uintptr_t>(externalRamScratchBuff)) % PluginMemory::kUnit;
    const uint32_t most = std::min((SHARED_SCRATCH_MEMORY_SIZE - skip) & ~(PluginMemory::kUnit - 1u), kFenceMost - kFenceUnit);
    if (!fenceTried) // before the first plugin of this start
    {
        fenceTried = true;
        fenceCheck = checkFence(externalRamScratchBuff + skip, SHARED_SCRATCH_MEMORY_SIZE - skip);
    }
    if (!kUnprotected && !fenceCheck.good())
        return Result::kRefused;
    Result r = loadInto(s, path, externalRamScratchBuff + skip, most);
    if (r == Result::kOk)
    {
        r = tryVoices(s);
        s.info.bytes = (fenceReady() ? kStacks : 0) + s.arena.reach() + kSpare + kSoundBytes;
        info = s.info;
    }
    s.plugin = {};
    s.arena.init(nullptr, 0);
    return r;
}

// The first byte that no sample uses
static uint32_t samplesUse()
{
    uint32_t end = mtProject.used_memory;
    for (int i = 0; i < kSampleInstrumentsCount; i++)
    {
        const strSampleMemory& m = mtProject.sampleMemory[i];
        if (!mtProject.instrument[i].isActive)
            continue;
        const uint32_t frames = m.isStreamed || m.ramFrames > 0 ? m.ramFrames : mtProject.instrument[i].sample.length;
        for (const int16_t* start : m.address)
            if (start != nullptr)
                end = std::max(end, (uint32_t)(start + frames - externalRamSampleMemory) * 2u);
    }
    return end;
}

uint32_t sampleMemoryLimit() { return pluginMemory.limit(); }
uint32_t sampleMemoryFree()
{
    const uint32_t used = samplesUse();
    return used < pluginMemory.limit() ? pluginMemory.limit() - used : 0;
}

static void limitChanged()
{
    (void)watched(pluginMemory.taken() != 0);
    mtProject.max_memory = pluginMemory.limit();
    // the Sample Editor's and Break Lab's work area ends where the samples' room ends
    externalRamEffectsBuff = externalRamSampleMemory + (EDIT_BUFF_OFFSET - pluginMemory.taken()) / 2;
    for (mtEffect* effect : sampleEditorEffect)
        if (effect != nullptr)
            effect->clearLoadedData();
}

Result openPlugin(int part, const char* path)
{
    if (part < 0 || part >= kParts || slot(part).plugin.api != nullptr)
        return Result::kRefused;
    Info info;
    Result r = measure(path, info);
    if (r != Result::kOk)
        return r;
    const int piece = pluginMemory.take(info.bytes, samplesUse(), (uint32_t)reinterpret_cast<uintptr_t>(externalRamSampleMemory));
    if (piece < 0)
        return Result::kNoMemory;
    if (!watched(true)) // the piece is taken: it stays on until that is given back
    {
        pluginMemory.giveBack(piece);
        return Result::kRefused;
    }
    Slot& s = slot(part);
    r = loadInto(s, path, reinterpret_cast<uint8_t*>(externalRamSampleMemory) + pluginMemory.from(piece), pluginMemory.bytes(piece));
    if (r == Result::kOk)
        r = tryVoices(s);
    if (r != Result::kOk)
    {
        s.plugin = {};
        s.arena.init(nullptr, 0);
        pluginMemory.giveBack(piece);
        (void)watched(pluginMemory.taken() != 0);
        return r;
    }
    s.info.bytes = pluginMemory.bytes(piece);
    s.piece = piece;
    if (s.type != nullptr)
        s.type->name = std::string("PLUG-") + s.info.name; // also the folder of its presets: never a built-in synth's
    limitChanged();
    return Result::kOk;
}

void closePlugin(int part)
{
    if (part < 0 || part >= kParts || slot(part).plugin.api == nullptr)
        return;
    Slot& s = slot(part);
    assert(s.voices == 0); // its code must not be running
    if (s.voices != 0)
        return;
    s.plugin = {};
    s.arena.init(nullptr, 0);
    pluginMemory.giveBack(s.piece);
    s.piece = -1;
    if (s.type != nullptr)
        s.type->name = "PLUG";
    limitChanged();
}

bool isOpen(int part) { return part >= 0 && part < kParts && slot(part).plugin.api != nullptr; }
const Info& info(int part) { return slot(part).info; }
Stop stopped(int part) { return isOpen(part) ? slot(part).stopped : Stop::kNo; }

Stop takeStopped(int& part)
{
    for (part = 0; part < kParts; part++)
    {
        const Stop why = stopped(part);
        if (why != Stop::kNo && !slot(part).told)
        {
            slot(part).told = true;
            return why;
        }
    }
    return Stop::kNo;
}
bool breakOnPurpose(bool crash)
{
    for (int part = 0; part < kParts; part++)
    {
        Slot& s = slot(part);
        if (!isOpen(part) || s.stopped != Stop::kNo || s.times.calls < 1000)
            continue;
        const uint32_t at = (uint32_t)reinterpret_cast<uintptr_t>(s.plugin.api->voice_render_audio) & ~1u;
        if (at - s.room >= s.roomBytes)
            return false;
#if defined(__arm__)
        __asm volatile("cpsid i");
        *reinterpret_cast<volatile uint16_t*>(at) = crash ? 0xDE00 : 0xE7FE; // udf #0; b .
        __asm volatile("dsb\n isb" ::: "memory");
        *reinterpret_cast<volatile uint32_t*>(0xE000EF70u) = at & ~31u; // as in PsynImage.cpp
        __asm volatile("dsb" ::: "memory");
        *reinterpret_cast<volatile uint32_t*>(0xE000EF50u) = 0u;
        __asm volatile("dsb\n isb\n cpsie i" ::: "memory");
#endif
        return true;
    }
    return false;
}
int loadPercent(int part) { return isOpen(part) ? slot(part).load : 0; }

// ---- a voice ------------------------------------------------------------------------------------------------------

class Voice final : public polysynth::InstrumentVoice
{
  public:
    Voice(int slotIdx, int voiceIdx) : s(slot(slotIdx))
    {
        if (s.plugin.api == nullptr)
            return; // stays silent
        void* made = nullptr;
        if (call(s, [&] { tell(made, s.plugin.api->create_voice(voiceIdx)); }))
            voice = made;
        s.voices += voice != nullptr;
    }
    ~Voice() override
    {
        if (voice == nullptr)
            return;
        call(s, [&] { s.plugin.api->destroy_voice(voice); });
        s.voices--;
    }
    void onMidiEvent(const InstrumentVoiceContext& ctx, const MidiEvent& event) override
    {
        if (voice == nullptr || s.plugin.api->voice_on_midi_event == nullptr)
            return;
        const PsynVoiceContext c = context(ctx);
        PsynMidiEvent e{};
        e.type = static_cast<uint8_t>(event.type);
        e.channel = event.channel;
        if (event.type == MidiEvent::Type::kPitchBendChange)
            e.pitch_bend = event.data.pitchBendChange.value;
        else
        {
            e.data1 = event.data.rawData.value1;
            e.data2 = event.data.rawData.value2;
        }
        callWithPatch([&] { s.plugin.api->voice_on_midi_event(voice, &c, &e); });
    }
    void onParamChange(int id, Patch::optional_paramvalue_t value) override
    {
        if (voice == nullptr || s.plugin.api->voice_on_param_change == nullptr || id < 0 || id >= kMaxParams)
            return;
        // a value between two choices can stop a plugin for good (seen with PHZ)
        const float v = value.has_value() ? (s.choice[id] ? std::round(*value) : *value) : 0.0f;
        callWithPatch([&] { s.plugin.api->voice_on_param_change(voice, id, value.has_value(), v); });
    }
    void renderVoiceAudio(const InstrumentVoiceContext& ctx, std::optional<polysynth::AudioBufferStereoRef>,
                          polysynth::AudioBufferStereoRef out, std::span<polysynth::AudioBufferRef> aux) override
    {
        const PsynVoiceContext c = context(ctx);
        float* ours[kOuts] = { out[0].data(), out[1].data(), aux.size() > 0 ? aux[0].data() : nullptr, aux.size() > 1 ? aux[1].data() : nullptr };
        if (voice != nullptr && !blockIsFull())
        {
            const Lent lent(s, ours);
            float* sends[2] = { lent.to[2], lent.to[3] };
            if (callWithPatch([&] { s.plugin.api->voice_render_audio(voice, &c, lent.to[0], lent.to[1], sends, (int)std::min<size_t>(aux.size(), 2)); }))
            {
                lent.takeBack();
                return;
            }
        }
        std::ranges::fill(out[0], 0.0f); // also after half a block
        std::ranges::fill(out[1], 0.0f);
        for (auto b : aux)
            std::ranges::fill(b, 0.0f);
    }
    void renderPostProcessAudio(const InstrumentVoiceContext& ctx, polysynth::AudioBufferStereoRef out) override
    {
        if (voice == nullptr || s.plugin.api->voice_render_post_process == nullptr)
            return;
        const PsynVoiceContext c = context(ctx);
        float* ours[kOuts] = { out[0].data(), out[1].data(), nullptr, nullptr };
        const Lent lent(s, ours);
        if (call(s, [&] { s.plugin.api->voice_render_post_process(voice, &c, lent.to[0], lent.to[1]); }))
            lent.takeBack();
        else
        {
            std::ranges::fill(out[0], 0.0f);
            std::ranges::fill(out[1], 0.0f);
        }
    }
    bool isActive() override { return ask(s.plugin.api ? s.plugin.api->voice_is_active : nullptr, true); }
    bool handlesAnyNote() override { return ask(s.plugin.api ? s.plugin.api->voice_handles_any_note : nullptr, false); }
    bool handlesNote(polysynth::note_t note) override
    {
        if (voice == nullptr || s.plugin.api->voice_handles_note == nullptr)
            return false;
        bool answer = false;
        return call(s, [&] { tell(answer, s.plugin.api->voice_handles_note(voice, note)); }, true) && answer;
    }
    tiny_optional<polysynth::note_t> getLastNote() override
    {
        if (voice == nullptr || s.plugin.api->voice_get_last_note == nullptr)
            return {};
        int n = -1;
        if (!call(s, [&] { tell(n, (int)s.plugin.api->voice_get_last_note(voice)); }, true) || n < 0 || n > 127)
            return {};
        return static_cast<polysynth::note_t>(n);
    }
    tiny_optional<float> getCurrentNoteVelocity() override
    {
        float v = 0.0f;
        if (voice == nullptr || s.plugin.api->voice_get_current_velocity == nullptr)
            return {};
        bool answer = false;
        if (!call(s, [&] { float its = 0.0f; tell(answer, s.plugin.api->voice_get_current_velocity(voice, &its)); v = its; }, true) || !answer)
            return {};
        return v;
    }
    void clearPreviousNotes() override
    {
        if (voice == nullptr || s.plugin.api->voice_clear_previous_notes == nullptr)
            return;
        call(s, [&] { s.plugin.api->voice_clear_previous_notes(voice); });
    }

  private:
    static PsynVoiceContext context(const InstrumentVoiceContext& c) { return { .tempo = c.tempo, .pitchbend_range_semitones = 2.0f }; }
    bool ask(bool (*question)(void*), bool otherwise)
    {
        if (voice == nullptr)
            return false;
        if (question == nullptr)
            return otherwise && s.stopped == Stop::kNo;
        bool answer = false;
        return call(s, [&] { tell(answer, question(voice)); }, true) && answer;
    }
    template<class F> bool callWithPatch(F&& f) // setPatch() is not virtual in our library
    {
        Patch* const now = getPatch();
        const bool other = now != patchSeen && s.plugin.api->voice_set_patch != nullptr;
        if (!call(s, [&]
                  {
                      if (other)
                          s.plugin.api->voice_set_patch(voice, now);
                      f();
                  }))
            return false;
        patchSeen = now;
        return true;
    }
    // The plugin's own buffers for a block, filled with what ours hold, and back. Without the fence: ours themselves
    struct Lent
    {
        // one block; the small memcpy() goes byte by byte
        __attribute__((optimize("no-tree-loop-distribute-patterns"))) static void copy(float* __restrict to, const float* __restrict from)
        {
            for (int i = 0; i < kBlock; i += 4)
            {
                const float a = from[i], b = from[i + 1], c = from[i + 2], d = from[i + 3];
                to[i] = a;
                to[i + 1] = b;
                to[i + 2] = c;
                to[i + 3] = d;
            }
        }
        float* to[kOuts];
        float* const* ours;
        Lent(Slot& s, float* const (&o)[kOuts]) : ours(o)
        {
            for (int i = 0; i < kOuts; i++)
            {
                to[i] = o[i] == nullptr || !fenceReady() ? o[i] : s.sound + i * kBlock;
                if (to[i] != o[i])
                    copy(to[i], o[i]);
            }
        }
        void takeBack() const
        {
            for (int i = 0; i < kOuts; i++)
                if (to[i] != ours[i])
                    copy(ours[i], to[i]);
        }
    };
    Slot& s;
    void* voice = nullptr;
    Patch* patchSeen = nullptr;
};

static void describe(int part, Patch& patch, Metadata& metadata)
{
    Slot& s = slot(part);
    metadata.instrumentTypeId = kFirstTypeId + part;
    metadata.outputChannels = Metadata::OutputChannels::kMono;
    metadata.maxVoices = 8;
    metadata.params.clear();
    metadata.layoutFlat.sections.clear();
    if (s.plugin.api != nullptr)
    {
        metadata.outputChannels = static_cast<Metadata::OutputChannels>(std::min<int>(s.plugin.header.output_channels, 2));
        metadata.rendersAuxSends = s.plugin.header.renders_aux_sends != 0;
        metadata.maxVoices = s.info.voices;
        Builder builder{ metadata, part };
        if (!call(s, [&] { s.plugin.api->create_metadata(&patch, &builder); }))
        {
            metadata.params.clear();
            metadata.layoutFlat.sections.clear();
            builder.hasMacros = false;
        }
        if (builder.hasMacros)
            metadata.initDefaultMacros = [macros = std::move(builder.macros)](auto& to)
            {
                for (size_t i = 0; i < macros.size() && i < to.size(); i++)
                    if (!macros[i].displayName.empty())
                        to[i] = macros[i];
            };
    }
    if (metadata.params.empty()) // no plugin: a silent part still needs one parameter and one page
    {
        metadata.params.push_back({ .displayName = "No plugin", .defaultValue = 0.0f, .minValue = 0.0f, .maxValue = 1.0f });
        metadata.layoutFlat.sections.push_back(
          { .name = "Plugin", .shortName = "Plugin",
            .elements = { { .type = Metadata::EditorLayout::EditorElement::Type::kParam, .id = 0 } } });
    }
    metadata.layout23 = metadata.layoutFlat;
}

#if defined(__arm__)
#endif

bool reportDue(bool playing)
{
    somethingNew |= playing && blocksSeen.blocks != 0;
    const bool due = wasPlaying && !playing && somethingNew;
    wasPlaying = playing;
    somethingNew &= !due;
    return due;
}

int reportText(char* to, size_t size)
{
    const auto us = [](uint64_t cycles) { return (unsigned long)(cycles / 720u); }; // the stock clock
    int n = snprintf(to, size, "== plugin test\r\nfence: %s; %d writes outside, %d stopped, %d left memory as it was; own room %s, overrun %s, registers %s; cost %lu cycles a call, %lu a question\r\n",
                     fenceCheck.good() ? "GOOD" : "NOT GOOD, plugins stay off", fenceCheck.tried, fenceCheck.stopped, fenceCheck.unchanged, fenceCheck.inside ? "ok" : "NO",
                     fenceCheck.overrun ? "ok" : "NO", fenceCheck.registers ? "ok" : "NO", (unsigned long)fenceCheck.cost, (unsigned long)fenceCheck.costBrief);
    n += snprintf(to + n, size - n, "audio blocks with a plugin: %lu, late %lu, with a plugin left out %lu\r\n", (unsigned long)blocksSeen.blocks, (unsigned long)blocksSeen.late, (unsigned long)blocksSeen.full);
    for (int i = 0; i < kParts; i++)
    {
        const Slot& s = slot(i);
        if (s.plugin.api == nullptr)
            continue;
        const CallTimes& t = s.times;
        n += snprintf(to + n, size - n, "synth %d: %s, %lu bytes, load %d %%, stopped %d; %lu calls, mean %lu us, longest %lu us; over 250 us %lu, 500 %lu, 1000 %lu, 2000 %lu; cut %lu\r\n", i + 1, s.info.name,
                      (unsigned long)s.info.bytes, s.load, (int)s.stopped, (unsigned long)t.calls, us(t.calls != 0 ? t.all / t.calls : 0), us(t.longest), (unsigned long)t.over[0], (unsigned long)t.over[1],
                      (unsigned long)t.over[2], (unsigned long)t.over[3], (unsigned long)t.cut);
    }
    return n;
}

void registerTypes(polysynth::InstrumentTypeRegistry& registry)
{
#if defined(__arm__)
    if (!kUnprotected)
        fenceInit(twSysTickBody);
#endif
    for (int part = 0; part < kParts; part++)
    {
        auto type = std::make_unique<polysynth::InstrumentType>(polysynth::InstrumentType{
          .name = "PLUG",
          .createMetadata = [part](Patch& patch, Metadata& metadata) { describe(part, patch, metadata); },
          .createVoice = [part](int voice) -> std::unique_ptr<polysynth::InstrumentVoice> { return std::make_unique<Voice>(part, voice); } });
        slot(part).type = type.get();
        registry.addInstrumentType(kFirstTypeId + part, std::move(type));
    }
}
} // namespace twpsyn
#endif
