#!/usr/bin/env python3
"""Twisted (TG-126, 127, 133): Ducking.cpp block by block, and MixerScenes.cpp with a playing sequencer, fades, power cuts and damaged files."""
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STUB = r"""
#pragma once
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include <iterator>
#define PLATFORM_IMX
#define AUDIO_CORE_RAM
#define EXTERNAL_RAM
#define __NOINIT(x)
#define AudioNoInterrupts()
#define AudioInterrupts()
#define AUDIO_SAMPLE_RATE_EXACT 44100.0f
#define AUDIO_BLOCK_SAMPLES 128
inline uint32_t gClock = 0; // ms
struct elapsedMillis { uint32_t from = gClock; operator unsigned long() const { return gClock - from; } };
struct Mixer { int32_t m[11], p[11]; int touched = 0; Mixer() { for (int i = 0; i < 11; i++) m[i] = p[i] = 65536; } void gain(unsigned c, float g) { slideTo(c, (int32_t)(g * 65536.0f)); } void slideTo(unsigned c, int32_t g) { p[c] = m[c]; m[c] = g; touched++; } };
enum class MixerAndFxChannelType { kLeft, kRight };
struct Fx { Mixer side[2]; Mixer* getTracksMixer(MixerAndFxChannelType t) { return &side[(int)t]; } };
struct audioEngine
{
    enum class SynthParam { kVolume, kMacro1 }; enum class SynthValuesSource { kInstrument };
    Fx fx; int muted[8] = {}; float synth[3] = {}; Fx* getMixerAndFx() { return &fx; } void refreshTrackVolume() {} void refreshAllSends() {} void refreshLineInStreamVolume() {}
    uint8_t macro[3][6] = {}; int turned = 0; void setSynthParam(SynthParam p, int i, float v, SynthValuesSource) { if (p == SynthParam::kVolume) synth[i] = v; else { macro[i][(int)p - 1] = (uint8_t)v; turned++; } } void muteTrack(int i, int s) { muted[i] = s; }
};
inline audioEngine engine;
struct Values { uint8_t trackVolume[8], trackMute[8], reverbVolume, delayVolume, dryMixVolume, lineInVolume, reverbMute, delayMute, dryMixMute, lineInMute; struct { float gainDb; uint8_t macroValue[6]; } synthPart[3]; };
inline struct { Values values; } mtProject; inline int getProjectActiveSampleTracks() { return 8; }
struct Sequencer { enum enSeqState { SEQ_STATE_STOP, SEQ_STATE_PLAY_PATTERN }; enSeqState state = SEQ_STATE_STOP; int pos = 0, end = 31; bool late = false; enSeqState getSeqState() { return state; } int getGlobalPos() { return pos; } bool lateInStep() { return late; } uint8_t getPatternLengthWithSel() { return end; } float getStepPeriodMs() { return 88.0f; } };
inline Sequencer sequencer;
enum { fmIdle };
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteOpen, kWriteCreateNew }; using Bytes = std::vector<uint8_t>; std::map<std::string, Bytes> files; std::string open; size_t at = 0; int left = -1;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; } // false: the power is gone
    bool exists(const char* p) { return files.count(p); }
    std::tuple<bool, void*> openFile(const char* p, FileOpenMode m = kRead) { if (m == kRead) { if (!files.count(p)) return { false, nullptr }; } else { if (!step()) return { false, nullptr }; if (m == kWriteCreateNew) files[p] = {}; files[p]; } open = p; at = 0; return { true, this }; }
    bool seekFile(size_t to, void*) { at = to; return true; }
    int32_t readFile(void* to, size_t n, void*) { auto& f = files[open]; if (at >= f.size()) return 0; n = std::min(n, f.size() - at); memcpy(to, f.data() + at, n); at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, void*) { auto* b = (const uint8_t*)from; auto& f = files[open]; for (size_t k = 0; k < n; k += 32) { if (!step()) return -1; if (f.size() < at + k + 32) f.resize(at + k + 32, 0xA5); memcpy(f.data() + at + k, b + k, 32); } at += n; return (int32_t)n; }
    void closeFile(void*) {}
};
struct Manager { FileSystem* fs; int changed = 0; FileSystem* getFileSystem() { return fs; } int getStatus() { return fmIdle; } void setProjectStructChanged() { changed++; } }; inline Manager newFileManager;
constexpr char cWorkspaceTwistedMixerFilePath[] = "Workspace/patterns/twistedMixer";
struct BreakLabMemory { static uint32_t sum(const void* d, size_t n) { uint32_t h = 2166136261u; for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t*)d)[i]) * 16777619u; return h; }
    static bool copyFile(const char* a, const char* b) { auto& f = newFileManager.fs->files; if (!f.count(a)) f.erase(b); else f[b] = f[a]; return true; } };
"""
TEST = r"""
#include "Ducking.cpp"
#include "MixerScenes.cpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
using namespace mixer_scenes;
static std::mt19937 rnd(7);
static int any(int n) { return (int)(rnd() % n); }
static void audioBlock() { if (ducking::running) ducking::block(); }
static Mixer& side(int s) { return engine.fx.side[s]; }
static bool flat() { for (int s = 0; s < 2; s++) for (int i = 0; i < 11; i++) if (side(s).m[i] != 65536 || side(s).p[i] != 65536) return false; return true; }

static void duckingAlone()
{
    ducking::Settings off; CHECK(off.valid() && off.source == 0); ducking::set(off);
    side(0).touched = side(1).touched = 0; for (int i = 0; i < 5000; i++) { ducking::noteOn(any(12), any(67)); audioBlock(); } CHECK(side(0).touched == 0 && side(1).touched == 0 && flat()); // off: nobody touches the mixer
    for (int amount = 0; amount <= 100; amount += 5) for (int hold = 0; hold <= 50; hold += 10) for (int release : { 1, 3, 12, 50, 200 })
    {
        ducking::Settings s; s.source = 1; s.amount = amount; s.hold = hold; s.release = release; s.targets = 0x502; ducking::set(s); CHECK(flat());
        side(0).touched = 0; ducking::noteOn(1, 0); audioBlock(); CHECK(side(0).touched == 0); // another track
        ducking::noteOn(0, 5); int blocks = 0, low = 0; int32_t last = 65536; const int32_t depth = (int32_t)((1.0f - amount / 100.0f) * 65536.0f);
        while (ducking::running) { audioBlock(); blocks++; CHECK(blocks < 2000); for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) if (!(s.targets >> i & 1)) CHECK(side(k).m[i] == 65536); else { CHECK(side(k).p[i] == last && side(k).m[i] >= depth && side(k).m[i] <= 65536); } const int32_t now = side(0).m[1]; if (blocks > 1) CHECK(now >= last); low += now == depth; last = now; }
        CHECK(flat()); if (amount) { const float ms = blocks * 128 / 44.1f, want = hold * 10 + release * 10; CHECK(low >= 1 && ms > want - 6 && ms < want + 15); }
    }
    for (int round = 0; round < 3000; round++) // anything at any time: each block starts where the last one ended, and it always comes back
    {
        if (any(4) == 0) { ducking::Settings s; s.source = any(9); s.instrument = any(3); s.amount = any(101); s.hold = any(51); s.release = 1 + any(200); s.targets = any(2048); ducking::set(s); CHECK(ducking::get().targets == s.targets); }
        for (int b = any(60); b > 0; b--)
        {
            if (any(15) == 0) ducking::noteOn(any(12), any(4));
            int32_t was[2][11]; for (int k = 0; k < 2; k++) memcpy(was[k], side(k).m, sizeof(was[k]));
            audioBlock(); for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) CHECK(side(k).m[i] == was[k][i] || side(k).p[i] == was[k][i]);
        }
    }
    { ducking::Settings s; s.source = 1; s.release = 200; s.targets = 3; ducking::set(s); for (int b = 0; b < 600; b++) { if (b % 50 == 0) ducking::noteOn(0, 0); audioBlock(); if (b == 300) { s.targets = 1; ducking::set(s); } if (b > 302) CHECK(side(0).m[1] == 65536 && side(0).p[1] == 65536); } CHECK(side(0).m[0] < 65536); } // taken out while the kick goes on
    for (int b = 0; b < 1500; b++) audioBlock();
    CHECK(!ducking::running); ducking::set(off); for (int b = 0; b < 3; b++) audioBlock(); CHECK(flat());
}

static Values anyMixer() { Values v = {}; for (int i = 0; i < 8; i++) { v.trackVolume[i] = any(101); v.trackMute[i] = any(2); } v.reverbVolume = any(101); v.delayVolume = any(101); v.dryMixVolume = any(101); v.lineInVolume = any(101); v.reverbMute = any(2); v.delayMute = any(2); v.dryMixMute = any(2); v.lineInMute = any(2); for (auto& p : v.synthPart) p.gainDb = -96 + any(217) * 0.5f; return v; }
static bool same(const Values& a, const Values& b) { return !memcmp(a.trackVolume, b.trackVolume, 8) && !memcmp(a.trackMute, b.trackMute, 8) && !memcmp(&a.reverbVolume, &b.reverbVolume, 8) && a.synthPart[0].gainDb == b.synthPart[0].gainDb && a.synthPart[1].gainDb == b.synthPart[1].gainDb && a.synthPart[2].gainDb == b.synthPart[2].gainDb; }
static Values& now_() { return mtProject.values; }
static void pass(int ms) { for (; ms > 0; ms--) { gClock++; update(); } }

static void scenes()
{
    FileSystem card; newFileManager.fs = &card; CHECK(!used(0) && !recall(0)); load(); CHECK(!used(0) && !recall(3) && duck().source == 0);
    Values kept[kScenes]; for (int i = 0; i < kScenes; i++) { now_() = kept[i] = anyMixer(); store(i); CHECK(used(i) && last() == i); }
    setRecall(When::now, 0); for (int n = 0; n < 200; n++) { now_() = anyMixer(); const int i = any(kScenes); CHECK(recall(i) && same(now_(), kept[i])); for (int t = 0; t < 8; t++) CHECK(engine.muted[t] == kept[i].trackMute[t]); for (int t = 0; t < 3; t++) CHECK(engine.synth[t] == kept[i].synthPart[t].gainDb); }
    for (int f = 1; f < 8; f++) for (int n = 0; n < 20; n++) // a fade: no step back, ends exactly, a muted track comes from silence or goes there first
    {
        setRecall(When::now, f); const Values from = anyMixer(); now_() = from; const int i = any(kScenes); CHECK(recall(i)); const int length = (int)(kFades[f] * 88.0f); int heardLast[8];
        for (int t = 0; t < 8; t++) { heardLast[t] = now_().trackMute[t] ? 0 : now_().trackVolume[t]; CHECK(heardLast[t] == (from.trackMute[t] ? 0 : from.trackVolume[t])); }
        for (int ms = 0; ms < length + 5; ms++) { pass(1); for (int t = 0; t < 8; t++) { const int h = now_().trackMute[t] ? 0 : now_().trackVolume[t]; const int goal = kept[i].trackMute[t] ? 0 : kept[i].trackVolume[t]; const int begin = from.trackMute[t] ? 0 : from.trackVolume[t]; if (goal >= begin) CHECK(h >= heardLast[t]); else CHECK(h <= heardLast[t]); if (length > 300) CHECK(abs(h - heardLast[t]) <= 3); heardLast[t] = h; } }
        CHECK(same(now_(), kept[i]));
    }
    setRecall(When::now, 5); now_() = anyMixer(); recall(2); pass(200); recall(3); pass(200); recall(1); pass(5000); CHECK(same(now_(), kept[1])); recall(4); pass(100); store(6); CHECK(same(now_(), kept[4])); kept[6] = kept[4]; recall(5); pass(10); clear(5); CHECK(!used(5) && same(now_(), kept[5])); now_() = kept[5]; store(5);
    // while it plays: just before the boundary, never after it
    for (const auto w : { When::bar, When::pattern }) for (int end : { 31, 15, 11, 47, 0 }) for (int from = 0; from <= end; from++) for (const int stall : { 0, 11, 40 })
    {
        setRecall(w, 0); sequencer.state = Sequencer::SEQ_STATE_PLAY_PATTERN; sequencer.end = end; now_() = kept[0]; recall(1); CHECK(waiting() == 1); int ticks = from * 88, came_ = -1;
        for (int ms = 0; ms < 6000 && came_ < 0; ms++) { ticks++; sequencer.pos = ticks / 88 % (end + 1); sequencer.late = ticks % 88 >= 77; gClock++; if (stall == 0 || ms % stall == stall - 1) update(); if (waiting() < 0) came_ = ticks; }
        CHECK(came_ > 0 && same(now_(), kept[1])); const int step = came_ / 88 % (end + 1), into = came_ % 88; const bool before = into >= 77 && (step == end || (w == When::bar && step % 16 == 15)); const bool justAfter = stall >= 11 && into <= stall && (step == 0 || (w == When::bar && step % 16 == 0)); CHECK(before || justAfter);
        if (stall <= 11 && end > 0) CHECK(before || into <= 11);
    }
    sequencer.state = Sequencer::SEQ_STATE_STOP; now_() = kept[2]; recall(3); pass(1); CHECK(same(now_(), kept[3])); // stopped: at once
    recall(0); clear(0); CHECK(waiting() < 0); pass(5); CHECK(!used(0));
}

static void card()
{
    int cuts = 0, damaged = 0; const char* project = "Projects/A/patterns/twistedMixer";
    for (int cut = 0; cut < 110; cut++)
    {
        FileSystem c; newFileManager.fs = &c; load(); CHECK(flush() && c.files.empty()); // nothing changed, nothing written
        Values v[4]; for (int i = 0; i < 3; i++) { now_() = v[i] = anyMixer(); store(i); CHECK(flush()); load(); for (int k = 0; k <= i; k++) CHECK(used(k)); CHECK(!used(i + 1)); }
        CHECK(c.files.begin()->second.size() == 1024);
        c.left = cut; bool done = true; for (int n = 0; n < 6 && done; n++) { now_() = anyMixer(); ducking::Settings s; s.source = 1 + n; setDuck(s); store(3); done = flush(); } cuts += !done; const int reached = done ? 6 : duck().source; c.left = -1;
        load(); CHECK(used(0) && used(1) && used(2)); CHECK(duck().source == (done ? 6 : reached - 1) || duck().source == reached); setRecall(When::now, 0); recall(1); CHECK(same(now_(), v[1]));
        now_() = v[0]; store(2); CHECK(flush()); load(); now_() = {}; recall(2); CHECK(same(now_(), v[0])); // goes on after the cut
        now_() = v[1]; store(4); CHECK(copy(cWorkspaceTwistedMixerFilePath, project) && c.files[project] == c.files[cWorkspaceTwistedMixerFilePath]); clear(4); flush(); CHECK(copy(project, cWorkspaceTwistedMixerFilePath)); load(); CHECK(used(4)); // saved with what was not written yet, and opened
    }
    FileSystem c; newFileManager.fs = &c; load(); ducking::Settings s; s.source = 3; setDuck(s); flush(); s.source = 4; setDuck(s); flush(); auto& f = c.files[cWorkspaceTwistedMixerFilePath]; const auto good = f;
    for (size_t bit = 0; bit < good.size() * 8; bit++) { f = good; f[bit / 8] ^= 1 << (bit % 8); load(); CHECK(duck().source == (bit < 4096 ? 4 : 3)); damaged++; }
    f.assign(700, 0x55); load(); CHECK(duck().source == 0); c.files.clear(); load(); CHECK(duck().source == 0 && !ducking::running && copy(project, cWorkspaceTwistedMixerFilePath) && c.files.empty());
    s.source = 2; setDuck(s); pass(1400); CHECK(c.files.empty()); pass(200); CHECK(c.files.size() == 1); // by itself, shortly after the last change
    printf("ducking and mixer snapshots: all passed, %d power cuts, %d damaged files\n", cuts, damaged);
}

static void macros() // with the mixer, alone, or not at all; what does not come stays as it is
{
    FileSystem card; newFileManager.fs = &card; load(); CHECK(brings() == Brings::mixer && !performanceScene(0));
    const auto some = [] { Values v = anyMixer(); for (auto& p : v.synthPart) for (auto& m : p.macroValue) m = (uint8_t)any(129); return v; };
    const auto macrosAre = [](const Values& v) { for (int i = 0; i < 3; i++) if (memcmp(now_().synthPart[i].macroValue, v.synthPart[i].macroValue, 6)) return false; return true; };
    Values kept[kScenes]; for (int i = 0; i < kScenes; i++) { now_() = kept[i] = some(); store(i); }
    for (int n = 0; n < 600; n++)
    {
        const Brings what = (Brings)any(3); setBrings(what); setRecall(When::now, any(2) * any(8)); const Values from = some(); now_() = from; for (int i = 0; i < 3; i++) memcpy(engine.macro[i], from.synthPart[i].macroValue, 6);
        const int i = any(kScenes); engine.turned = 0; CHECK(recall(i)); const int length = (int)(kFades[fade()] * 88.0f) + 6; uint8_t last[18]; for (int k = 0; k < 18; k++) last[k] = now_().synthPart[k / 6].macroValue[k % 6];
        for (int ms = 0; ms < length; ms += 2) { pass(2); if (what == Brings::macros) CHECK(same(now_(), from)); for (int k = 0; k < 18; k++) { const int h = now_().synthPart[k / 6].macroValue[k % 6], a = from.synthPart[k / 6].macroValue[k % 6], b = kept[i].synthPart[k / 6].macroValue[k % 6]; CHECK(what == Brings::mixer ? h == a : b >= a ? h >= last[k] && h <= b : h <= last[k] && h >= b); CHECK(engine.macro[k / 6][k % 6] == h); last[k] = (uint8_t)h; } }
        CHECK(macrosAre(what == Brings::mixer ? from : kept[i]) && same(now_(), what == Brings::macros ? from : kept[i]) && engine.turned <= 18 * 128);
    }
    for (int i = 0; i < kScenes; i++) { uint8_t row[12]; for (auto& x : row) x = (uint8_t)any(5); const uint16_t tracks = (uint16_t)any(65536); storePerformanceScene(i, row, tracks); setBrings(Brings::all); CHECK(flush()); load(); const Performance* p = performanceScene(i); CHECK(p && p->tracks == tracks && brings() == Brings::all); for (int k = 0; k < 12; k++) CHECK(p->row[k] == (row[k] < 4 ? row[k] : 0)); CHECK(!performanceScene(i + 1)); }
}
int main() { duckingAlone(); scenes(); card(); macros(); }
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/stub.h", "w").write(STUB); open(d + "/t.cpp", "w").write(TEST); os.mkdir(d + "/breakLab")
    for n in ("Audio.h", "mtAudioEngine.h", "breakLab/breakLabMemory.h", "elapsedMillis.h", "fileManager.h", "fileManagerDefs.h", "mtSequencer.h", "mtStructs.h", "cr_section_macros.h"):
        open(os.path.join(d, n), "w").write('#include "stub.h"\n')
    for n in ("core/AudioEngine/Ducking.h", "core/AudioEngine/Ducking.cpp", "core/FileManager/MixerScenes.h", "core/FileManager/MixerScenes.cpp"):
        open(os.path.join(d, os.path.basename(n)), "w").write(open(os.path.join(ROOT, n)).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-include", d + "/stub.h", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
