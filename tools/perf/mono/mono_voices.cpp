// Twisted (CE-003): whole sample voices (AudioVoice: player, bit depth, filter, amplifier, panning, meter; two sides) played by a
// random player. The same program on two versions of the source must give the same samples at every point where a voice
// leaves: both sides of the filter (sends), the amplifier (side-chain) and the panning, and the same meter values.
//   mono_voices <seed> <blocks>          on a computer: one line with the hash (and with -DMONO how often the right side followed)
// Built for the firmware's processor it also prints instructions per block (run_mono_arm.sh).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
#include <tuple>
#include <string>
#define private public
#define protected public
#include "play_memory.h"
#include "AudioVoice.h"
#undef private
#undef protected
#include "wavHeaderReader.h"
#ifdef TW_ARM
extern "C" void tw_timer_start(void); extern "C" uint32_t tw_timer_now(void);
#else
static void tw_timer_start() {} static uint32_t tw_timer_now() { return 0; }
#endif
#ifndef VOICES
#define VOICES 2
#endif
strMtProject mtProject;
uint8_t isBlockedInstrument[48];
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}
bool readHeader(strWavFileHeader*, FileSystem::FileHandle) { return false; }
struct FakeTimer final : Timer { uint32_t t = 0; uint32_t micros() override { return t; } uint32_t millis() override { return t / 1000; } void delay(int) override {} uint32_t clockCycles() override { return 0; } uint32_t clockCyclesPerUs() override { return 600; } void scheduleMidiClockUs(uint32_t, void (*)()) override {} void cancelMidiClock() override {} } timer;

// the stream manager: reads as the firmware's getSample() does, with gaps in the ring at set places
#if __has_include("TwistedPerf.h")
#include "TwistedPerf.h"
TwPerfCounters twPerfCounters;
void twPerfCount(volatile uint32_t* c) { *c = *c + 1u; }
#endif
constexpr int kLength = 20000;
static int16_t* sound[3];
static int swapped = 0; // 1: left and right of the stereo samples changed over
#ifdef TW_ARM // nothing streamed is played there
VoiceStreamManager voiceStreamManager;
void VoiceStreamManager::notifyNoteOn(int, int, uint32_t, uint32_t, uint32_t, uint32_t, uint8_t, bool, float, uint32_t) {}
void VoiceStreamManager::notifyNoteOff(int) {}
void VoiceStreamManager::updateVoicePlayhead(int, uint32_t, int8_t, float) {}
bool VoiceStreamManager::getSlicePreCache(int, uint8_t, int, uint32_t, const int16_t*&, uint32_t&) const { return false; }
int16_t VoiceStreamManager::getSample(int, int, uint32_t, const int16_t*, uint32_t) { return 0; }
static void fillRings() {}
#else
#include "../AudioEngine/VoiceStreamManager.cpp"
static uint32_t gapPlace = 3;
// The card, between two audio blocks: the ring holds the samples around the playhead, except when the card is late
static void fillRings()
{
    static uint32_t n = 0; n++;
    for (int i = 0; i < 2; i++)
    {
        auto& v = voiceStreamManager.voices[i];
        if (!v.active || (n / 23 + i) % 7 == gapPlace) continue;
        const uint32_t from = v.currentFrame > 1500 ? v.currentFrame - 1500 : 0, to = std::min<uint32_t>(from + 5000, kLength);
        for (int c = 0; c < 2; c++) for (uint32_t f = from; f < to; f++) s_voiceRingBuffers[i][c][f & VoiceStreamManager::kRingMask] = v.isStereo ? sound[(c ^ swapped) ? 2 : 0][f] : sound[1][f];
        v.validStartFrame = from; v.validEndFrame = to;
    }
}
#endif

#ifndef TW_ARM // dspApplyGain.cpp has ARM instructions: the same sums, for both versions
void applyGain(int16_t* d, int32_t& to, int32_t& from)
{
    if (to == 65536 && from == 65536) return;
    const int32_t step = (to - from) / AUDIO_BLOCK_SAMPLES; int32_t m = from;
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++, m += step) { const int64_t v = ((int64_t)m * d[i]) >> 16; d[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
    from = to;
}
#endif
static uint32_t rng = 1;
static uint32_t next() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static int rnd(int n) { return (int)((next() >> 7) % (uint32_t)n); }

template<int N> struct Sink : AudioStream
{
    audio_block_t* q[N]; uint64_t h[2] = { 1469598103934665603ull, 1469598103934665603ull }; bool pan = true;
    Sink() : AudioStream(N, q) {}
    void mix(int side, uint32_t u) { h[side] = (h[side] ^ u) * 1099511628211ull; }
    void update() override
    {
        for (int c = 0; c < N; c++)
        {
            audio_block_t* b = receiveReadOnly(c);
            if (!pan && c % 6 < 2) { if (b) release(b); continue; }
            if (!b) { mix(c & 1, 0xDEAD + c / 2); continue; }
#ifndef TW_ARM
            for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) mix(c & 1, (uint16_t)b->data[i]);
#endif
            release(b);
        }
    }
};
static bool streams = false, symmetric = false;
static AudioVoice voice[VOICES];
static Sink<6 * VOICES> sink;
__attribute__((aligned(32))) static audio_block_t pool[128];
using V = AudioVoice;

template<class F> static void both(F f, void (*between)() = nullptr) { f(V::kLeft); if (between) between(); f(V::kRight); }
static long blocks = 0, followed = 0, eligibleMono = 0;
static uint8_t playing[VOICES];
static void block()
{
#ifdef MONO
    for (int v = 0; v < VOICES; v++)
    {
        auto& l = voice[v].memoryPlayer[0]; auto& r = voice[v].memoryPlayer[1];
        if (isBlockedInstrument[l.currentInstrIdx] || l.envelope.state == 0) continue;
        l.letRightFollow(); followed += r.follow; r.follow = false; eligibleMono += !mtProject.sampleMemory[playing[v]].isStereo;
    }
#endif
    fillRings();
    AudioStream::update_all();
    timer.t += 2902; blocks++;
#ifdef TRACE
    fprintf(stderr, "b %ld %016llx", blocks, (unsigned long long)(sink.h[0] ^ sink.h[1] * 3)); for (int v = 0; v < VOICES; v++) fprintf(stderr, " i%d m%d st%d/%d fs%d,%d", playing[v], voice[v].memoryPlayer[0].currentPlayMode, voice[v].memoryPlayer[0].envelope.state, voice[v].memoryPlayer[1].envelope.state, voice[v].filter[0].silentCycle, voice[v].filter[1].silentCycle); fputc(10, stderr);
#endif
}
static void setUp()
{
    for (int k = 0; k < 3; k++) { sound[k] = (int16_t*)calloc(kLength + 4096, 2); double p = 0; for (int i = 0; i < kLength + 4096; i++) { p += 0.02 + 0.00001 * i * (k + 1); sound[k][i] = (int16_t)(12000 * sin(p) + 6000 * sin(7.3 * p + k) + (int)(next() >> 20) - 2048); } }
    AudioStream::initialize_memory(pool, 128); AudioPlayMemory::initNotesLookup(false); AudioPlayMemory::initGranularShapeLookup(); AudioFilterStateVariable::initCutoffLookup();
    mtProject.values.globalTempo = 170.0f;
    for (int i = 0; i < 48; i++)
    {
        auto& in = mtProject.instrument[i]; auto& mem = mtProject.sampleMemory[i];
        static const uint8_t modes[] = { playModeSingleShot, playModeLoopForward, playModeLoopBackward, playModePingpong, playModeSlice, playModeBeatSlice, playModeGranular, playModeAkaizer, playModeWavetable };
        in.isActive = 1; in.playMode = modes[i % 9]; in.volume = 40 + i; in.panning = 50; in.startPoint = 0; in.endPoint = 65535; in.loopPoint1 = 20000; in.loopPoint2 = 41000;
        const int kind = i / 9; // 0, 1: mono, 2: stereo, 3: mono, streamed, 4: stereo, streamed
        mem.isStereo = kind == 2 || kind == 4; mem.address[0] = sound[kind % 2]; mem.address[1] = mem.isStereo ? sound[2] : mem.address[0]; if (mem.isStereo && swapped) std::swap(mem.address[0], mem.address[1]);
        mem.sampleHash = 0; mem.isStreamed = streams && kind >= 3 && in.playMode != playModeGranular && in.playMode != playModeWavetable && in.playMode != playModeAkaizer; mem.preCacheFrames = mem.isStreamed ? 1500 : 0; mem.ramFrames = mem.isStreamed ? 1500 : kLength;
        in.sample.type = in.playMode == playModeWavetable ? 1 : 0; in.sample.length = kLength; in.sample.address = mem.address[0]; in.sample.wavetable_window_size = 1024; in.sample.wavetableWindowNumber = kLength / 1024;
        in.sliceNumber = 6; for (int k = 0; k < 6; k++) in.slices[k] = (uint16_t)(65535 * k / 6); in.granular.grainLength = 700; in.granular.currentPosition = 20000; in.granular.shape = i % 3; in.granular.type = (i / 3) % 3;
    }
    for (int v = 0; v < VOICES; v++)
    {
        both([&](V::VoiceChannels c) { auto& p = *voice[v].getMemoryPlayer(c); p.init(&timer, c, v); p.setInterpolationEnable(true); p.envelopeReleaseNoteOn(1.0f); p.setSamplePointsSource(c ? voice[v].getMemoryPlayer(V::kLeft) : nullptr); p.envelopeAttack(0); p.envelopeHold(0); p.envelopeDecay(0); p.envelopeSustain(1); p.envelopeRelease(60); voice[v].getFilter(c)->disconnect(); voice[v].getFilter(c)->setCutoff(0.6f); });
        for (int c = 0; c < 2; c++) { new AudioConnection(voice[v].getPanningAmplifier((V::VoiceChannels)c), 0, &sink, 6 * v + c); new AudioConnection(voice[v].getFilter((V::VoiceChannels)c), 0, &sink, 6 * v + 2 + c); new AudioConnection(voice[v].getAmplifier((V::VoiceChannels)c), 0, &sink, 6 * v + 4 + c); }
    }
}
// something the player does to a voice, on both sides; sometimes an audio block falls between the two
static void action(int v)
{
    void (*cut)() = rnd(12) == 0 && !symmetric ? block : nullptr;
    auto P = [&](auto f) { both([&](V::VoiceChannels c) { f(*voice[v].getMemoryPlayer(c)); }, cut); };
    const int what = rnd(34);
#ifdef TRACE
    fprintf(stderr, "  action %d voice %d cut %d\n", what, v, cut != nullptr);
#endif
    const int a = rnd(65536), b = rnd(65536); const int8_t note = (int8_t)(36 + rnd(50)); const float g = rnd(1000) / 1000.0f;
    switch (what)
    {
        case 0: case 1: case 2: case 3: case 4: case 5: { const uint8_t i = (uint8_t)(streams && rnd(2) ? 27 + rnd(18) : rnd(3) ? rnd(18) : rnd(45)); playing[v] = i; const bool dice = rnd(15) == 0 && !symmetric; P([&](auto& p) { p.envelopeSetIsRandom(dice); p.envelopeNoteOn(i, note); }); break; }
        case 6: P([&](auto& p) { p.envelopeNoteOff(); }); break;
        case 7: P([&](auto& p) { p.setFineTune((int8_t)(a % 200 - 100), note); }); break;
        case 8: P([&](auto& p) { p.setTune((int8_t)(a % 48 - 24), note); }); break;
        case 9: P([&](auto& p) { p.setLP1((uint16_t)a); }); break;
        case 10: P([&](auto& p) { p.setLP2((uint16_t)b); }); break;
        case 11: P([&](auto& p) { p.setForcedPoints(a / 4, a / 2, a / 2 + b / 4, 60000); p.setPointsForceFlag(); }); break;
        case 12: P([&](auto& p) { p.clearPointsForceFlag(); }); break;
        case 13: P([&](auto& p) { if (a & 1) p.setReverse(); else p.clearReverse(); }); break;
        case 14: P([&](auto& p) { p.setGranularPosition((uint16_t)a); }); break;
        case 15: P([&](auto& p) { p.setGranularGrainLength((uint16_t)(200 + a % 3000)); }); break;
        case 16: P([&](auto& p) { p.setGranularWave((uint8_t)(a % 3)); p.setGranularLoopMode((uint8_t)(b % 3)); }); break;
        case 17: P([&](auto& p) { p.setWavetableWindow((int16_t)(a % 19)); }); break;
        case 18: P([&](auto& p) { p.setSlidePitch(a & 1, (uint8_t)b, 0.1f + g); }); break;
        case 19: P([&](auto& p) { p.setForcedGlide((uint16_t)(a % 3000)); p.setGlideForceFlag(); }); break;
        case 20: P([&](auto& p) { p.setAkaizerStretchOverride((uint16_t)(a % 400)); p.setAkaizerCycleOverride((uint16_t)(b % 2000)); }); break;
        case 21: P([&](auto& p) { p.envelopeAttack(a % 300); p.envelopeDecay(b % 300); p.envelopeSustain(g); p.envelopeRelease(a % 700); }); break;
        case 22: P([&](auto& p) { p.envelopeSetWavetable((uint8_t)(a % 4), (uint8_t)(b % 100), (uint8_t)a, (uint8_t)(b % 100)); }); break;
        case 23: P([&](auto& p) { p.envelopeSetLoop(a & 1); }); break;
        case 24: P([&](auto& p) { p.setInterpolationEnable(a & 1); }); break;
        case 25: case 26: both([&](V::VoiceChannels c) { voice[v].getFilter(c)->setCutoff(g); }, cut); break;
        case 27: both([&](V::VoiceChannels c) { voice[v].getFilter(c)->setType((uint8_t)(a % 3)); }, cut); break;
        case 28: both([&](V::VoiceChannels c) { if (a % 3) voice[v].getFilter(c)->connect(); else voice[v].getFilter(c)->disconnect(); voice[v].getFilter(c)->resonance(0.7f + 4 * g); }, cut); break;
        case 29: both([&](V::VoiceChannels c) { voice[v].getFilter(c)->setOverdriveAmount((uint8_t)(a % 3 ? 0 : b % 100)); }, cut); break;
        case 30: both([&](V::VoiceChannels c) { voice[v].getBitDepth(c)->setBitDepth((uint8_t)(a % 3 ? 16 : 4 + b % 12)); }, cut); break;
        case 31: case 32: both([&](V::VoiceChannels c) { voice[v].getAmplifier(c)->gain(a % 5 ? g : 1.0f); }, cut); break;
        case 33: { const float pan = g; both([&](V::VoiceChannels c) { voice[v].getPanningAmplifier(c)->gain(c ? pan : 1.0f - pan); }, cut); if (rnd(6) == 0) isBlockedInstrument[rnd(48)] ^= 1; break; }
    }
}
static void meters() { for (auto& v : voice) for (int c = 0; c < 2; c++) if (v.getRMS((V::VoiceChannels)c)->available()) { const float f = v.getRMS((V::VoiceChannels)c)->read(); uint32_t u; memcpy(&u, &f, 4); sink.mix(c, u); } }

// mono_voices <seed> <blocks> [ram|stream|swap] [full]     prints the hashes of the left and the right side
//   ram: no streamed samples. swap: left and right of every stereo sample changed over. full: nothing shared (CE-003 off)
int main(int argc, char** argv)
{
#ifndef TW_ARM
    const std::string mode = argc > 3 ? argv[3] : "ram"; streams = mode != "ram"; swapped = mode == "swap"; symmetric = argc > 4 && !strcmp(argv[4], "sym"); sink.pan = !symmetric;
#endif
    setUp();
#ifdef MONO
    if (argc > 4 && !strcmp(argv[4], "full")) for (auto& v : voice) { v.memoryPlayer[0].hasRight = false; v.rms[0].hasRight = false; }
#endif
#ifdef TW_ARM
    tw_timer_start(); // eight tracks, one note each, by kind
    static const char* const what[] = { "mono, single shot", "mono, forward loop, filter on", "mono, granular, filter on", "mono, Akaizer", "stereo, single shot", "stereo, forward loop, filter on" };
    static const uint8_t which[] = { 0, 1, 6, 7, 18, 19 };
    for (int k = 0; k < 6; k++)
    {
        for (int v = 0; v < VOICES; v++) both([&](V::VoiceChannels c) { auto& p = *voice[v].getMemoryPlayer(c); p.envelopeNoteOn(which[k], (int8_t)(60 + v)); if (k == 1 || k == 2 || k == 5) voice[v].getFilter(c)->connect(); else voice[v].getFilter(c)->disconnect(); voice[v].getAmplifier(c)->gain(0.7f); voice[v].getPanningAmplifier(c)->gain(0.8f); });
        for (int i = 0; i < 20; i++) block();
        const uint32_t t = tw_timer_now(); for (int i = 0; i < 40; i++) block();
        printf("%s: %lu instructions per block\n", what[k], (unsigned long)(tw_timer_now() - t));
    }
    const uint32_t t = tw_timer_now(); for (int v = 0; v < VOICES; v++) both([&](V::VoiceChannels c) { voice[v].getMemoryPlayer(c)->envelopeSetIdle(); }); for (int i = 0; i < 40; i++) block();
    printf("silence: %lu instructions per block\n", (unsigned long)(tw_timer_now() - t));
    printf("sound %08lx%08lx\n", (unsigned long)(sink.h[0] ^ sink.h[1] * 3 >> 32), (unsigned long)(sink.h[0] ^ sink.h[1] * 3));
    return 0;
#else
    rng = (uint32_t)atoi(argv[1]) * 2654435761u + 1; gapPlace = rnd(7); const long n = argc > 2 ? atol(argv[2]) : 1000;
    while (blocks < n) { for (int v = 0; v < VOICES; v++) for (int k = rnd(4); k > 0; k--) action(v); for (int k = rnd(12); k >= 0; k--) block(); if (rnd(4) == 0) meters(); }
    printf("%016llx %016llx\n", (unsigned long long)sink.h[0], (unsigned long long)sink.h[1]); fprintf(stderr, "%ld of %ld mono voice blocks followed\n", followed, eligibleMono); return 0;
#endif
}
