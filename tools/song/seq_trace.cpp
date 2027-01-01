// Twisted: the firmware's own sequencer (mtSequencer.cpp, mtSequencer_patternEdit.cpp, fileManagerSong.cpp) on a computer.
// It is ticked as the audio interrupt ticks it, and every note, MIDI message and clock is written down with its tick.
//   seq_trace random <seed> <old lengths 0/1>   one random project: the same text from two versions = the same music
// Old lengths: tracks 9 to 16 with out-of-date length bytes, as earlier editors left them. Those tracks are not played
// backwards then: earlier versions began at the out-of-date length, outside the pattern, which is corrected.
#include "fileManager.h"
#include "mtAudioEngine.h"
#include "mtSequencer.h"
#include "mtStructs.h"
#include "core/interfacePopups.h"
#include "sampleRecorder/sampleRecorder.h"
#include "core/songTimer.h"
#include "core/interface.h"
#include "mtMidi.h"
#include "util_math.h"
#include "patternEditor/patternEditor.h"
#include "performanceMode/performanceMode.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#define RAW(type, name, count) extern "C" { alignas(64) char raw_##name[sizeof(type) * (count) + 4096] asm(#name); }
RAW(cFileManager, newFileManager, 1)
RAW(audioEngine, engine, 1)
RAW(playerEngine, instrumentPlayer, 8)
RAW(cSampleRecorder, sampleRecorder, 1)
RAW(cPatternEditor, patternEditor, 1)
RAW(InterfacePopups, mtPopups, 1)
RAW(Interface, mtInterface, 1)
RAW(cPerformanceMode, performanceMode, 1)
RAW(cSongTimer, songTimer, 1)
strMtProject mtProject;
strMtConfig mtConfig;
extern Sequencer sequencer;

static long tick = 0;
std::vector<std::string> events;
static bool record = true;
static void event(const char* format, ...)
{
    if (!record) return;
    char text[120]; int n = snprintf(text, sizeof(text), "%ld ", tick);
    va_list a; va_start(a, format); vsnprintf(text + n, sizeof(text) - n, format, a); va_end(a);
    events.push_back(text);
}
// what was played: tick, track, note, volume
struct Played { long tick; int track, note, volume; };
std::vector<Played> played;

uint8_t playerEngine::noteOn(uint8_t instr, int8_t note, int8_t vol, uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    const int track = int(this - instrumentPlayer);
    event("on %d %d %d %d %d %d %d %d", track, instr, note, vol, a, b, c, d);
    if (record) played.push_back({ tick, track, note, vol });
    return 0;
}
void playerEngine::noteOff(int8_t o) { event("off %d %d", int(this - instrumentPlayer), o); }
void playerEngine::seqFx(uint8_t a, uint8_t b, uint8_t c) { event("fx %d %d %d %d", int(this - instrumentPlayer), a, b, c); }
void playerEngine::setStepVelocity(int8_t v) { event("vol %d %d", int(this - instrumentPlayer), v); }
void sendMidiNoteOn(uint8_t n, uint8_t v, uint8_t c, bool s) { event("mon %d %d %d %d", n, v, c, s); if (record) played.push_back({ tick, 100 + c, n, v }); }
void sendMidiNoteOff(uint8_t n, uint8_t v, uint8_t c, bool s) { event("moff %d %d %d %d", n, v, c, s); }
void sendCC(uint8_t a, uint8_t b, uint8_t c, bool s) { event("cc %d %d %d %d", a, b, c, s); }
void sendProgramChange(uint8_t a, uint8_t b, bool s) { event("pc %d %d %d", a, b, s); }
void sendPitchbend(int16_t a, int8_t b, bool s) { event("pb %d %d %d", a, b, s); }
void sendAfterTouch(uint8_t a, uint8_t b, bool s) { event("at %d %d %d", a, b, s); }
void sendPolyPressure(uint8_t a, uint8_t b, uint8_t c, bool s) { event("pp %d %d %d %d", a, b, c, s); }
void sendMidiClock() { event("clock"); }
void sendMidiStart() { event("start"); }
void sendMidiStop() { event("stop"); }
void midiSetClockSubBlockOffsetUs(uint32_t) {}
void midiSetClockSubBlockTiming(double, double) {}
void cbkSetCurrentExporterOnLastStep() { event("export end"); }
void cbkTurnOffPerformanceMode() {}
void audioEngine::endAllFx(bool) {}
bool audioEngine::isSynthFx(uint8_t t) { return false; }
void audioEngine::seqSynthFx(uint8_t, uint8_t, uint8_t, uint8_t) {}
void audioEngine::makeMetronomeTick(uint8_t) {}
void audioEngine::setLastUsedVoice(uint8_t) {}
void cSongTimer::start() {}
void cSongTimer::stop() {}
bool Interface::isPerformanceModeScreenActive() { return false; }
bool Interface::isPatternScreenActive() { return false; }
uint8_t isInScale(uint8_t, uint8_t, uint8_t) { return 1; }
int16_t getActualTrack() { return 0; }
void cFileManager::setActualPatternStructChanged() {}
#ifndef PATTERN_SCREEN
void cFileManager::storePatternUndoRevision() {}
void cFileManager::storeSongUndoRevision(uint8_t) {}
#endif
bool cFileManager::isPatternLoading() { return false; }
uint8_t cFileManager::getLoadedPatternIndex() { return uint8_t(loadedPattern); }
enumStepPopups InterfacePopups::getStepPopupState() { return stepPopupNone; }

// the card
std::map<int, Sequencer::strPattern> card;
Sequencer::strPattern fileManagerPerformancePatternBuffer;
static int numberIn(const char* path) { const char* p = strrchr(path, '_'); return p ? atoi(p + 1) : 0; }
bool cFileManager::readPatternFile(const char* path, Sequencer::strPattern* p) { const int n = numberIn(path); if (!card.count(n)) return 0; *p = card[n]; return 1; }
bool cFileManager::writePatternFile(const char* path, Sequencer::strPattern* p) { card[numberIn(path)] = *p; return true; }
void cFileManager::onPatternFileWritten(uint8_t) {}
static int projectMarks = 0; // how often the project was marked as changed
void cFileManager::setProjectStructChanged() { projectMarks++; }
bool cFileManager::saveWorkspacePatternNow(uint8_t n) { card[n] = *sequencer.getActualPattern(); return true; }
bool cFileManager::loadWorkspacePatternNow(uint8_t n) { *sequencer.getPatternToLoadFromFile() = card[n]; loadedPattern = n; return true; }
bool cFileManager::loadPerformanceTrackToBuffer(uint8_t n, uint8_t t)
{
    fileManagerPerformancePatternBuffer.track[t] = card[n].track[t];
    fileManagerPerformancePatternBuffer.track[t].length = card[n].track[0].length;
    return true;
}
void cFileManager::checkVersionAndTranslate(Sequencer::strPattern*) {}
#ifndef REAL_SONG
void TwistedSong::clearBlockColours(uint8_t, uint8_t, uint8_t) {}
void TwistedSong::copyBlockColours(uint8_t, uint8_t, uint8_t, uint8_t, uint8_t) {}
#else
bool cFileManager::createWorkspaceDirs() { return true; }
#endif
void InterfacePopups::show(uint8_t, const char*, uint8_t) {}
void Sequencer::twCaptureLog(bool, uint8_t, int8_t, uint8_t) {}
void Sequencer::twCapturePoll() {}
uint8_t cPatternEditor::getPreviousUsedFx() { return 0; }
uint8_t cPatternEditor::getPreviousUsedFxValue() { return 0; }
void cPatternEditor::setPreviousUsedFx(uint8_t) {}
void cPatternEditor::setPreviousUsedFxValue(uint8_t) {}
void cPatternEditor::refreshEditStateFromOutsideModule() {}
uint8_t isEditMode() { return 1; }
uint8_t isMultiSelection() { return 0; }
void mainLoop()
{
    auto& h = newFileManager.handover;
    if (!h.pending()) return;
    const int p = h.take();
    *sequencer.getPatternToLoadFromFile() = card[p];
    newFileManager.loadedPattern = p;
    h.loaded(p);
}
void run(long ticks) { for (long i = 0; i < ticks; i++) { sequencer.tick_uStep(); if (++tick % 200 == 0) mainLoop(); } }
constexpr long kStepTicks = 576;

static uint32_t seed = 1;
int rnd(int n) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return int(seed % uint32_t(n)); }

void setUp()
{
    sequencer.~Sequencer(); new (&sequencer) Sequencer();
    memset((void*)&newFileManager, 0, sizeof(cFileManager));
    memset((void*)&mtProject, 0, sizeof(mtProject));
    memset((void*)&mtConfig, 0, sizeof(mtConfig));
    mtConfig.midi.clkIn = clockIn_Internal;
    mtProject.values.globalTempo = 170.0f; mtProject.values.actualPattern = 1;
    for (auto& i : mtProject.instrument) i.volume = 50;
    newFileManager.setSongLoop(-1, -1);
    sequencer.init();
    card.clear(); events.clear(); played.clear(); tick = 0; record = true;
}
#ifndef TRACE_LIB
static Sequencer::strPattern randomPattern(bool oldLengths)
{
    Sequencer::strPattern p; sequencer.clearPattern(&p);
    const int last = rnd(3) ? (rnd(4) + 1) * 8 - 1 : rnd(40);
    for (int t = 0; t < kAllTracks; t++)
    {
        p.track[t].length = uint8_t(oldLengths && t >= 8 ? rnd(128) : last); // earlier editors left tracks 9 to 16 behind
        for (int s = 0; s <= last; s++)
        {
            auto& x = p.track[t].step[s];
            if (rnd(4)) continue;
            const int r = rnd(20);
            x.note = int8_t(r == 0 ? Sequencer::STEP_NOTE_OFF_DEFAULT : r == 1 ? Sequencer::STEP_NOTE_OFF_CUT : r == 2 ? Sequencer::STEP_NOTE_EMPTY : 24 + rnd(60));
            x.instrument = uint8_t(t < 8 && rnd(5) ? rnd(48) : kSampleInstrumentsCount + rnd(16));
            if (!rnd(3)) x.volume = int8_t(rnd(101));
            if (!rnd(4)) x.micromove = int8_t(rnd(100));
            for (auto& f : x.fx)
                if (!rnd(3))
                {
                    static const uint8_t types[] = { Sequencer::fx.FX_TYPE_ROLL, Sequencer::fx.FX_TYPE_ROLL, Sequencer::fx.FX_TYPE_CHANCE, Sequencer::fx.FX_TYPE_CHANCE, Sequencer::fx.FX_TYPE_MICROMOVE,
                        Sequencer::fx.FX_TYPE_OFF, Sequencer::fx.FX_TYPE_GATE_LENGTH, Sequencer::fx.FX_TYPE_SWING, Sequencer::fx.FX_TYPE_RANDOM_NOTE, Sequencer::fx.FX_TYPE_SEND_CC_A, Sequencer::fx.FX_TYPE_VOLUME };
                    f.type = types[rnd(sizeof(types))]; f.value = uint8_t(rnd(100));
                    if (!rnd(200)) f.type = Sequencer::fx.FX_TYPE_BREAK_PATTERN;
                }
        }
    }
    return p;
}
int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    seed = uint32_t(atoi(argv[2])) * 2654435761u + 1; const bool old = atoi(argv[3]) != 0;
    utilMathRandom::randomSeed(seed);
    setUp();
    for (int i = 1; i <= 4; i++) card[i] = randomPattern(old);
#ifdef MAX_TRACKS // a fifth word "hidden": only the hidden tracks have notes
    if (argc > 5) for (int i = 1; i <= 4; i++) for (int t = 0; t < atoi(argv[4]); t++) for (auto& step : card[i].track[t].step) { step.note = -1; for (auto& f : step.fx) f = {}; }
#endif
    for (int i = 0; i < 6; i++) mtProject.song.playlist[i] = uint8_t(1 + rnd(4));
    const int how = rnd(6);
    const int first = how < 3 ? mtProject.song.playlist[0] : 1;
    mtProject.values.actualPattern = first; *sequencer.getActualPattern() = card[first];
    switch (how)
    {
        case 0: case 1: case 2: sequencer.player.songMode = 1; if (how == 2) newFileManager.setSongLoop(1, 3); sequencer.play(); break;
        case 3: sequencer.playPattern(uint8_t(rnd(8))); break;
        case 4: { const int a = rnd(8), b = rnd(8); sequencer.setSelection(uint8_t(std::min(a, b)), 0, uint8_t(std::max(a, b)), 7); sequencer.playSelection(rnd(2)); break; }
        case 5: sequencer.enterPerformanceMode(); for (int t = 0; t < kAllTracks; t++) { const int m = rnd(4) ? 0 : rnd(20); if (t < 8 || !old) sequencer.setPerformancePlayMode(t, int8_t(m)); } sequencer.playPattern(); break;
    }
#ifdef MAX_TRACKS // seq_trace random <seed> <0/1> <4, 8, 12 or 16>: the project shows and plays only the first tracks (CE-047)
    if (argc > 4 && atoi(argv[4]) < 16) mtProject.values.maxTracksMark = uint8_t(0xA0 + atoi(argv[4]));
#endif
    const int queue = rnd(5);
    for (int part = 0; part < 12; part++)
    {
        run(kStepTicks * (3 + rnd(12)));
        if (part == 3 && queue == 0 && how == 3) { sequencer.sequencialSwitch_queuePattern(2); }
        if (part == 4 && how == 5) sequencer.setTrackToLoadOnSwitch(uint8_t(rnd(16)), uint8_t(2 + rnd(3)));
        if (part == 6 && how == 5) { const int t = rnd(old ? 8 : 16); sequencer.setPerformancePlayMode(t, int8_t(rnd(24))); }
    }
    for (auto& e : events) puts(e.c_str());
    for (int t = 0; t < kAllTracks; t++) printf("pos %d %d %u\n", sequencer.player.track[t].actual_pos, sequencer.player.track[t].actual_pos_absolute, unsigned(sequencer.player.track[t].passCount));
    printf("pattern %d song %d\n", mtProject.values.actualPattern, mtProject.song.playlistPos);
    return 0;
}
#endif
