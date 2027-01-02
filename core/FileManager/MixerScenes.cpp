#include "MixerScenes.h"

#if TW_MIXER_SCENES

#include "breakLab/breakLabMemory.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "elapsedMillis.h"
#include "mtAudioEngine.h"
#include "mtSequencer.h"
#include "mtStructs.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cmath>
#include <cstring>
#include <tuple>

namespace mixer_scenes
{
namespace
{
constexpr const char* kFile = cWorkspaceTwistedMixerFilePath;
constexpr int kSynthLow = -9600, kSynthHigh = 1200;
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t placeMemory[sizeof(Place)]; // load() fills it
Place& now = *reinterpret_cast<Place*>(placeMemory); // as on the card, or newer
bool loaded = false;
bool dirty = false;
uint32_t changedAt = 0;
int8_t next = -1, came = -1;
int lastStep = -1;
struct Levels { float track[8], reverb, delay, dry, lineIn, synth[3]; uint8_t macro[3][6]; };
struct Fade
{
    Levels from, to;
    uint32_t start, length; // ms
    int8_t scene;
};
constinit Fade fading = { {}, {}, 0, 0, -1 };

uint32_t millis()
{
    static elapsedMillis since;
    return since;
}

void changed()
{
    dirty = true;
    changedAt = millis();
}

void empty()
{
    memset(static_cast<void*>(&now), 0, sizeof(now));
    memcpy(now.id, "TWMX", 4);
    now.version = 1;
    now.duck = ducking::Settings();
}

Scene mixer()
{
    const auto& v = mtProject.values;
    Scene s = {};
    s.used = 1;
    for (int i = 0; i < 8; i++)
    {
        s.track[i] = std::min<uint8_t>(v.trackVolume[i], 100);
        s.tracksMuted |= (v.trackMute[i] != 0) << i;
    }
    s.reverb = std::min<uint8_t>(v.reverbVolume, 100);
    s.delay = std::min<uint8_t>(v.delayVolume, 100);
    s.dry = std::min<uint8_t>(v.dryMixVolume, 100);
    s.lineIn = std::min<uint8_t>(v.lineInVolume, 100);
    s.othersMuted = (v.reverbMute ? kReverb : 0) | (v.delayMute ? kDelay : 0) | (v.dryMixMute ? kDry : 0) | (v.lineInMute ? kLineIn : 0);
    for (int i = 0; i < 3; i++)
        s.synth[i] = (int16_t)std::clamp<long>(lroundf(v.synthPart[i].gainDb * 100.0f), kSynthLow, kSynthHigh);
    return s;
}

// a muted one counts as silent: it fades in from there, or out to there
Levels heard(const Scene& s)
{
    Levels l;
    for (int i = 0; i < 8; i++)
        l.track[i] = s.tracksMuted >> i & 1 ? 0.0f : s.track[i];
    l.reverb = s.othersMuted & kReverb ? 0.0f : s.reverb;
    l.delay = s.othersMuted & kDelay ? 0.0f : s.delay;
    l.dry = s.othersMuted & kDry ? 0.0f : s.dry;
    l.lineIn = s.othersMuted & kLineIn ? 0.0f : s.lineIn;
    for (int i = 0; i < 3; i++)
        l.synth[i] = s.synth[i] / 100.0f;
    return l;
}

bool has(Brings what) // mixer or macros
{
    return now.brings == (uint8_t)Brings::all || now.brings == (uint8_t)what;
}

void setMacros(const uint8_t (&from)[3][6], const uint8_t (&to)[3][6], float x)
{
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 6; k++)
        {
            uint8_t& value = mtProject.values.synthPart[i].macroValue[k];
            const auto want = (uint8_t)lroundf(from[i][k] + (to[i][k] - from[i][k]) * x);
            if (value == want) // a knob that stays costs nothing
                continue;
            value = want;
            engine.setSynthParam(audioEngine::SynthParam((int)audioEngine::SynthParam::kMacro1 + k), i, want, audioEngine::SynthValuesSource::kInstrument);
        }
}

void refresh(int scene)
{
    engine.refreshTrackVolume();
    engine.refreshAllSends();
    engine.refreshLineInStreamVolume();
    for (int i = 0; i < 3; i++)
        engine.setSynthParam(audioEngine::SynthParam::kVolume, i, mtProject.values.synthPart[i].gainDb, audioEngine::SynthValuesSource::kInstrument);
    if (scene >= 0) // mutes: only of tracks that the project shows
        for (int i = 0; i < getProjectActiveSampleTracks(); i++)
            engine.muteTrack(i, mtProject.values.trackMute[i]);
}

void setMutes(uint8_t tracks, uint8_t others)
{
    auto& v = mtProject.values;
    for (int i = 0; i < 8; i++)
        v.trackMute[i] = tracks >> i & 1;
    v.reverbMute = (others & kReverb) != 0;
    v.delayMute = (others & kDelay) != 0;
    v.dryMixMute = (others & kDry) != 0;
    v.lineInMute = (others & kLineIn) != 0;
}

void setAll(int scene)
{
    const Scene& s = now.scene[scene];
    auto& v = mtProject.values;
    newFileManager.setProjectStructChanged();
    if (has(Brings::macros))
        setMacros(now.macro[scene], now.macro[scene], 1.0f);
    if (!has(Brings::mixer))
        return;
    memcpy(v.trackVolume, s.track, sizeof(s.track));
    v.reverbVolume = s.reverb;
    v.delayVolume = s.delay;
    v.dryMixVolume = s.dry;
    v.lineInVolume = s.lineIn;
    for (int i = 0; i < 3; i++)
        v.synthPart[i].gainDb = s.synth[i] / 100.0f;
    setMutes(s.tracksMuted, s.othersMuted);
    refresh(scene);
}

void begin(int scene)
{
    next = -1;
    came = scene;
    const int steps = kFades[now.fade];
    if (steps == 0)
    {
        fading.scene = -1;
        return setAll(scene);
    }
    const Scene was = mixer();
    const Scene& s = now.scene[scene];
    fading.from = heard(was);
    fading.to = heard(s);
    fading.start = millis();
    fading.length = std::max<uint32_t>(1, (uint32_t)(sequencer.getStepPeriodMs() * steps));
    fading.scene = scene;
    for (int i = 0; i < 3; i++)
        memcpy(fading.from.macro[i], mtProject.values.synthPart[i].macroValue, sizeof(fading.from.macro[i]));
    memcpy(fading.to.macro, now.macro[scene], sizeof(fading.to.macro));
    if (!has(Brings::mixer))
        return;
    setMutes(was.tracksMuted & s.tracksMuted, was.othersMuted & s.othersMuted); // those that end muted fade out first
    auto& v = mtProject.values;
    for (int i = 0; i < 8; i++)
        v.trackVolume[i] = (uint8_t)fading.from.track[i];
    v.reverbVolume = (uint8_t)fading.from.reverb;
    v.delayVolume = (uint8_t)fading.from.delay;
    v.dryMixVolume = (uint8_t)fading.from.dry;
    v.lineInVolume = (uint8_t)fading.from.lineIn;
    refresh(scene);
}

void fadeOn()
{
    static uint32_t at = 0;
    const uint32_t t = millis();
    if (t - fading.start >= fading.length)
    {
        const int scene = fading.scene;
        fading.scene = -1;
        return setAll(scene);
    }
    if (t - at < 4) // a block is 3 ms
        return;
    at = t;
    const float x = (float)(t - fading.start) / fading.length;
    const auto between = [x](float a, float b) { return a + (b - a) * x; };
    if (has(Brings::macros))
        setMacros(fading.from.macro, fading.to.macro, x);
    if (!has(Brings::mixer))
        return;
    const auto level = [&](float a, float b) { return (uint8_t)lroundf(between(a, b)); };
    auto& v = mtProject.values;
    for (int i = 0; i < 8; i++)
        v.trackVolume[i] = level(fading.from.track[i], fading.to.track[i]);
    v.reverbVolume = level(fading.from.reverb, fading.to.reverb);
    v.delayVolume = level(fading.from.delay, fading.to.delay);
    v.dryMixVolume = level(fading.from.dry, fading.to.dry);
    v.lineInVolume = level(fading.from.lineIn, fading.to.lineIn);
    for (int i = 0; i < 3; i++)
        v.synthPart[i].gainDb = between(fading.from.synth[i], fading.to.synth[i]);
    refresh(-1);
}

// Shortly before the boundary, not after it: a track that comes back must already be open for the note on its first step
bool due()
{
    if (sequencer.getSeqState() == Sequencer::SEQ_STATE_STOP)
        return true;
    const int step = sequencer.getGlobalPos(), end = sequencer.getPatternLengthWithSel(); // the last step
    const int span = now.when == (uint8_t)When::bar ? 16 : 1024;
    const bool lastOne = step == end || step % span == span - 1;
    const bool late = sequencer.lateInStep();
    const bool missed = lastStep >= 0 && (step < lastStep || step / span != lastStep / span);
    lastStep = step;
    return (lastOne && late) || missed;
}

bool read(FileSystem* fs, void* file, int place, Place& to)
{
    return fs->seekFile(place * sizeof(Place), file) && fs->readFile(&to, sizeof(to), file) == (int32_t)sizeof(to) && to.valid();
}
} // namespace

bool Scene::valid() const
{
    if (used > 1 || reverb > 100 || delay > 100 || dry > 100 || lineIn > 100 || othersMuted > 15)
        return false;
    for (const auto t : track)
        if (t > 100)
            return false;
    for (const auto s : synth)
        if (s < kSynthLow || s > kSynthHigh)
            return false;
    return true;
}

bool Performance::valid() const
{
    return used <= 1 && std::all_of(std::begin(row), std::end(row), [](uint8_t r) { return r < 4; });
}

bool Place::valid() const
{
    if (memcmp(id, "TWMX", 4) != 0 || version != 1 || check != BreakLabMemory::sum(this, offsetof(Place, check)) ||
        when >= (uint8_t)When::count || fade >= std::size(kFades) || brings >= (uint8_t)Brings::count || eqInExports > 1 || !duck.valid())
        return false;
    for (const auto& all : macro)
        for (const auto& part : all)
            for (const auto value : part)
                if (value > kMacroMax)
                    return false;
    if (!std::all_of(std::begin(performance), std::end(performance), [](const Performance& p) { return p.valid(); }))
        return false;
    return std::all_of(std::begin(scene), std::end(scene), [](const Scene& s) { return s.valid(); });
}

void load()
{
    next = came = fading.scene = -1;
    dirty = false;
    loaded = true;
    empty();
    FileSystem* fs = newFileManager.getFileSystem();
    if (fs->exists(kFile))
    {
        auto [open, file] = fs->openFile(kFile);
        if (open)
        {
            alignas(4) Place p;
            for (int i = 0; i < 2; i++)
                if (read(fs, file, i, p) && p.number >= now.number)
                    now = p;
            fs->closeFile(file);
        }
    }
    ducking::set(now.duck);
}

bool flush()
{
    if (!dirty)
        return true;
    FileSystem* fs = newFileManager.getFileSystem();
    alignas(4) Place p = now;
    p.number++;
    p.check = BreakLabMemory::sum(&p, offsetof(Place, check));
    bool done = false;
    const bool there = fs->exists(kFile);
    auto [open, file] = fs->openFile(kFile, there ? FileSystem::FileOpenMode::kWriteOpen : FileSystem::FileOpenMode::kWriteCreateNew);
    if (open)
    {
        // number 1, 3, 5 in the first place; what was there before the first 2 is not valid, whatever it is
        done = fs->seekFile((p.number + 1) % 2 * sizeof(Place), file) && fs->writeFile(&p, sizeof(p), file) == (int32_t)sizeof(p);
        fs->closeFile(file);
    }
    changedAt = millis(); // refused: again in a while
    if (!done)
        return false;
    now = p;
    dirty = false;
    return true;
}

bool copy(const char* from, const char* to)
{
    const bool whole = strcmp(from, kFile) != 0 || flush();
    return BreakLabMemory::copyFile(from, to) && whole;
}

ducking::Settings duck() { return loaded ? now.duck : ducking::Settings(); }
void setDuck(const ducking::Settings& s)
{
    if (!s.valid())
        return;
    now.duck = s;
    ducking::set(s);
    changed();
}
When when() { return (When)now.when; }
int fade() { return now.fade; }
Brings brings() { return (Brings)now.brings; }
void setBrings(Brings what)
{
    if (fading.scene >= 0) // it arrives as it began
        setAll(fading.scene), fading.scene = -1;
    now.brings = (uint8_t)what;
    changed();
}
bool eqInExports() { return loaded && now.eqInExports != 0; }
void setEqInExports(bool on)
{
    now.eqInExports = on;
    changed();
}
const Performance* performanceScene(int i) { return loaded && i >= 0 && i < kScenes && now.performance[i].used ? &now.performance[i] : nullptr; }
void storePerformanceScene(int i, const uint8_t (&row)[12], uint16_t tracks)
{
    Performance& p = now.performance[i];
    p = {};
    p.used = 1;
    p.tracks = tracks;
    for (int k = 0; k < 12; k++)
        p.row[k] = row[k] < 4 ? row[k] : 0; // one that a controller moves has no place of its own
    changed();
}
void setRecall(When when, int fade)
{
    now.when = (uint8_t)when;
    now.fade = (uint8_t)std::clamp<int>(fade, 0, std::size(kFades) - 1);
    changed();
}

bool used(int scene) { return loaded && scene >= 0 && scene < kScenes && now.scene[scene].used; }
void store(int scene)
{
    if (fading.scene >= 0) // what it is going to is what it shows
        setAll(fading.scene), fading.scene = -1;
    now.scene[scene] = mixer();
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 6; k++)
            now.macro[scene][i][k] = std::min(mtProject.values.synthPart[i].macroValue[k], kMacroMax);
    came = scene;
    changed();
}
void clear(int scene)
{
    if (next == scene)
        next = -1;
    if (fading.scene == scene)
        setAll(scene), fading.scene = -1;
    if (came == scene)
        came = -1;
    now.scene[scene] = {};
    changed();
}
bool recall(int scene)
{
    if (!used(scene))
        return false;
    next = scene;
    lastStep = -1;
    if (now.when == (uint8_t)When::now)
        begin(scene);
    return true;
}
int waiting() { return next; }
int last() { return came; }

void update()
{
    if (!loaded)
        return;
    if (next >= 0 && due())
        begin(next);
    if (fading.scene >= 0)
        fadeOn();
    if (dirty && millis() - changedAt > 1500 && newFileManager.getStatus() == fmIdle)
        flush();
}
} // namespace mixer_scenes

#else
namespace mixer_scenes { bool eqInExports() { return false; } }
#endif
