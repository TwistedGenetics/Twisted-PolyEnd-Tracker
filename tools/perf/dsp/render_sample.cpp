// Twisted Performance Recovery Programme - sample-player render harness (P3, review 08).
// Builds the firmware's own AudioPlayMemory (play_memory*.cpp, effect_envelope.cpp) on the build machine
// and renders one voice to a file of 16-bit samples, so that a baseline build and a candidate build can be
// compared sample for sample (compare_sample.py).
//
// What is real: every line of the sample player and its amplitude envelope.
// What is stood in for (this file): the audio block pool and the "transmit" of a finished block, the
// project structure, and the SD streaming manager (resident samples only; streamed voices are not covered).
//
//   render_sample out.i16 note blocksHeld blocksReleased [key=value ...] [auto=op,lo,hi,every,seed ...]
// keys: mode len channel start loop1 loop2 end tune fine glide interp stream precache akstretch akcycle
//       wtsize wtnum wtwin slices slice thru grain gpos gshape gtype tempo
//       att dec sus rel   (amplitude envelope: ms, ms, 0..1, ms)
// auto ops (applied while the note is held, every `every` blocks): tune fine glide wtwin gpos grain
// renote=<note>,<block>: a second note-on while the first is held (glide, retrigger)
#include "play_memory.h"

#include "mtAudioEngine.h"
#include "mtStructs.h"
#include "wavHeaderReader.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// ---- stand-ins ---------------------------------------------------------------------------------------
strMtProject mtProject;
uint8_t isBlockedInstrument[48];
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}

AudioStream* AudioStream::first_update = nullptr;
// the wavetable-envelope file loader is linked in with its table code; no file is ever read here
bool readHeader(strWavFileHeader*, FileSystem::FileHandle)
{
    return false;
}

VoiceStreamManager voiceStreamManager;
void VoiceStreamManager::notifyNoteOn(int, int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned char,
                                      bool, float, unsigned int)
{
}
void VoiceStreamManager::notifyNoteOff(int) {}
void VoiceStreamManager::updateVoicePlayhead(int, unsigned int, signed char, float) {}
// Streamed voices (stream=1): the player's own streamed read path, served by an ideal stream. The first
// frames come from the pre-cache the player was given, the rest straight from the test sample, as if the
// SD ring buffer always had the frame ready. The stream manager itself (ring, card reads) is not covered.
static std::vector<int16_t> left, right;
int16_t VoiceStreamManager::getSample(int, int channel, unsigned int absFrame, short const* preCacheBase,
                                      unsigned int preCacheFrames)
{
    if (absFrame < preCacheFrames && preCacheBase != nullptr)
        return preCacheBase[absFrame];
    const std::vector<int16_t>& s = channel > 0 ? right : left;
    return absFrame < s.size() ? s[absFrame] : 0;
}
bool VoiceStreamManager::getSlicePreCache(int, unsigned char, int, unsigned int, short const*&, unsigned int&) const
{
    return false;
}

// audio block pool and output capture
static audio_block_t pool[8];
static bool poolUsed[8];
static std::vector<int16_t> captured;
static int transmits = 0, allocFails = 0;
audio_block_t* AudioStream::allocate(void)
{
    for (int i = 0; i < 8; i++)
        if (!poolUsed[i])
        {
            poolUsed[i] = true;
            pool[i].ref_count = 1;
            return &pool[i];
        }
    allocFails++;
    return nullptr;
}
void AudioStream::release(audio_block_t* block)
{
    if (block != nullptr)
        poolUsed[block - pool] = false;
}
void AudioStream::transmit(audio_block_t* block, unsigned char)
{
    transmits++;
    captured.insert(captured.end(), block->data, block->data + AUDIO_BLOCK_SAMPLES);
}

struct FakeTimer final : Timer
{
    uint32_t t = 0;
    uint32_t micros() override { return t; }
    uint32_t millis() override { return t / 1000; }
    void delay(int) override {}
    uint32_t clockCycles() override { return t * 600u; }
    uint32_t clockCyclesPerUs() override { return 600u; }
    void scheduleMidiClockUs(uint32_t, void (*)()) override {}
    void cancelMidiClock() override {}
};

// ---- test sample: deterministic, with strong harmonics, noise and zero crossings ----------------------
static std::vector<int16_t> makeSample(uint32_t length, uint32_t seed)
{
    std::vector<int16_t> s(length + 4096); // slack: the player reads a little past the end in some modes
    if (const char* path = getenv(seed == 1 ? "TW_SAMPLE_L" : "TW_SAMPLE_R")) // a sample of your own (test_akaizer_editor.py)
    {
        FILE* f = fopen(path, "rb");
        if (f == nullptr || fread(s.data(), sizeof(int16_t), length, f) != length)
            exit(2);
        fclose(f);
        return s;
    }
    uint32_t r = seed * 2654435761u + 12345u;
    double ph1 = 0, ph2 = 0;
    for (uint32_t i = 0; i < s.size(); i++)
    {
        r = r * 1664525u + 1013904223u;
        const double noise = ((int32_t)(r >> 8) % 2001 - 1000) / 1000.0;
        ph1 += 2.0 * M_PI * (110.0 + 0.002 * i) / 44100.0;
        ph2 += 2.0 * M_PI * 1733.0 / 44100.0;
        const double env = 0.35 + 0.65 * (0.5 + 0.5 * std::sin(i * 0.00071));
        const double v = env * (0.55 * std::sin(ph1) + 0.25 * std::sin(3.0 * ph1 + 0.3) + 0.12 * std::sin(ph2) + 0.08 * noise);
        s[i] = (int16_t)std::lround(v * 30000.0);
    }
    return s;
}

struct Auto
{
    std::string op;
    float lo, hi;
    int every;
    uint32_t state;
};

int main(int argc, char** argv)
{
    if (argc < 5)
    {
        fprintf(stderr, "usage: render_sample out.i16 note blocksHeld blocksReleased [key=value ...]\n");
        return 2;
    }
    const int note = atoi(argv[2]), held = atoi(argv[3]), released = atoi(argv[4]);

    memset(static_cast<void*>(&mtProject), 0, sizeof(mtProject));
    strInstrument& in = mtProject.instrument[0];
    in.isActive = 1;
    in.playMode = playModeSingleShot;
    in.startPoint = 0;
    in.loopPoint1 = 20000;
    in.loopPoint2 = 40000;
    in.endPoint = 65535; // MAX_16BIT
    in.volume = 100;
    in.panning = 50;
    in.sample.wavetable_window_size = 2048;
    in.sample.wavetableWindowNumber = 0;
    in.granular.grainLength = 441;
    in.granular.currentPosition = 20000;
    mtProject.values.globalTempo = 130.0f;
    uint32_t length = 132300; // 3 s
    int channel = 0, interp = 1, slices = 0;
    float att = 1.0f, dec = 0.0f, sus = 1.0f, rel = 30.0f;
    std::vector<Auto> autos;
    int renote = -1, renoteBlock = -1;
    int stream = 0, precache = 4096;
    int akStretch = 100, akCycle = 800; // Akaizer: stretch in percent, cycle length in samples

    for (int i = 5; i < argc; i++)
    {
        char key[32], kind[32];
        float v, lo, hi;
        int every;
        unsigned seed;
        if (sscanf(argv[i], "auto=%31[^,],%f,%f,%d,%u", kind, &lo, &hi, &every, &seed) == 5)
        {
            autos.push_back({ kind, lo, hi, every < 1 ? 1 : every, seed * 747796405u + 2891336453u });
            continue;
        }
        if (sscanf(argv[i], "renote=%d,%d", &renote, &renoteBlock) == 2)
            continue;
        if (sscanf(argv[i], "%31[^=]=%f", key, &v) != 2)
        {
            fprintf(stderr, "bad argument %s\n", argv[i]);
            return 2;
        }
        const std::string k = key;
        if (k == "mode") in.playMode = (uint8_t)v;
        else if (k == "len") length = (uint32_t)v;
        else if (k == "channel") channel = (int)v;
        else if (k == "start") in.startPoint = (uint16_t)v;
        else if (k == "loop1") in.loopPoint1 = (uint16_t)v;
        else if (k == "loop2") in.loopPoint2 = (uint16_t)v;
        else if (k == "end") in.endPoint = (uint16_t)v;
        else if (k == "tune") in.tune = (int8_t)v;
        else if (k == "fine") in.fineTune = (int8_t)v;
        else if (k == "glide") in.glide = (uint16_t)v;
        else if (k == "interp") interp = (int)v;
        else if (k == "wtsize") in.sample.wavetable_window_size = (uint16_t)v;
        else if (k == "wtnum") in.sample.wavetableWindowNumber = (uint32_t)v;
        else if (k == "wtwin") in.wavetableCurrentWindow = (uint32_t)v;
        else if (k == "slices") slices = (int)v;
        else if (k == "slice") in.selectedSlice = (uint8_t)v;
        else if (k == "thru") in.slicePlayThru = (uint8_t)v;
        else if (k == "grain") in.granular.grainLength = (uint16_t)v;
        else if (k == "gpos") in.granular.currentPosition = (uint16_t)v;
        else if (k == "gshape") in.granular.shape = (uint8_t)v;
        else if (k == "gtype") in.granular.type = (uint8_t)v;
        else if (k == "tempo") mtProject.values.globalTempo = v;
        else if (k == "akstretch") akStretch = (int)v;
        else if (k == "akcycle") akCycle = (int)v;
        else if (k == "stream") stream = (int)v;
        else if (k == "precache") precache = (int)v;
        else if (k == "att") att = v;
        else if (k == "dec") dec = v;
        else if (k == "sus") sus = v;
        else if (k == "rel") rel = v;
        else
        {
            fprintf(stderr, "unknown key %s\n", key);
            return 2;
        }
    }
    if (in.playMode == playModeWavetable)
    {
        if (in.sample.wavetableWindowNumber == 0)
            in.sample.wavetableWindowNumber = 64;
        length = in.sample.wavetable_window_size * in.sample.wavetableWindowNumber;
        in.sample.type = 1; // mtSampleTypeWavetable
    }
    if (slices > 0)
    {
        in.sliceNumber = (uint8_t)(slices > MAX_SLICE_NUMBER ? MAX_SLICE_NUMBER : slices);
        for (int s = 0; s < in.sliceNumber; s++)
            in.slices[s] = (uint16_t)((65535u * (uint32_t)s) / in.sliceNumber);
    }
    left = makeSample(length, 1);
    right = makeSample(length, 2);
    in.sample.length = length;
    in.sample.address = left.data();
    mtProject.sampleMemory[0].address[0] = left.data();
    mtProject.sampleMemory[0].address[1] = right.data();
    mtProject.sampleMemory[0].isStereo = true;
    mtProject.sampleMemory[0].isStreamed = stream != 0;
    mtProject.sampleMemory[0].preCacheFrames = stream != 0 ? (uint32_t)precache : 0;

    AudioPlayMemory::initNotesLookup(false);
    AudioPlayMemory::initGranularShapeLookup();
    static FakeTimer timer;
    static AudioPlayMemory player;
    player.init(&timer, channel, 0);
    player.setInterpolationEnable(interp != 0);
    player.envelopeDelay(0.0f);
    player.envelopeAttack(att);
    player.envelopeHold(0.0f);
    player.envelopeDecay(dec);
    player.envelopeSustain(sus);
    player.envelopeRelease(rel);

    if (in.playMode == playModeAkaizer)
    {
        player.setAkaizerStretchOverride((uint16_t)akStretch);
        player.setAkaizerCycleOverride((uint16_t)akCycle);
    }
    player.envelopeNoteOn(0, (int8_t)note);
    for (int b = 0; b < held + released; b++)
    {
        if (b == held)
            player.envelopeNoteOff();
        if (b == renoteBlock && b < held)
            player.envelopeNoteOn(0, (int8_t)renote);
        if (b < held)
            for (Auto& a : autos)
            {
                if (b == 0 || b % a.every != 0)
                    continue;
                a.state = a.state * 1664525u + 1013904223u;
                const float v = std::floor(a.lo + (a.hi - a.lo + 1.0f) * (float)(a.state >> 8) / 16777216.0f);
                if (a.op == "tune") player.setTune((int8_t)v, (int8_t)note);
                else if (a.op == "fine") player.setFineTune((int8_t)v, (int8_t)note);
                else if (a.op == "glide") player.setGlide((uint16_t)v, (int8_t)note, 0);
                else if (a.op == "wtwin") player.setWavetableWindow((int16_t)v);
                else if (a.op == "gpos") player.setGranularPosition((uint16_t)v);
                else if (a.op == "grain") player.setGranularGrainLength((uint16_t)v);
                else if (a.op == "akstretch") player.setAkaizerStretchOverride((uint16_t)v);
                else if (a.op == "akcycle") player.setAkaizerCycleOverride((uint16_t)v);
                else
                {
                    fprintf(stderr, "unknown auto op %s\n", a.op.c_str());
                    return 2;
                }
            }
        const int before = transmits;
        player.update();
        if (transmits == before) // the player sent nothing this block: silence, to keep the block count
            captured.insert(captured.end(), AUDIO_BLOCK_SAMPLES, 0);
        timer.t += 2902;
    }
    if (allocFails != 0)
    {
        fprintf(stderr, "block pool ran out (%d): a block was not released\n", allocFails);
        return 3;
    }
#ifdef TW_SELFTEST_BREAK
    if (!captured.empty()) // CI self-test only: one sample changed, so the comparison must fail
        captured[captured.size() / 2] ^= 1;
#endif
    FILE* out = fopen(argv[1], "wb");
    if (out == nullptr)
        return 2;
    fwrite(captured.data(), sizeof(int16_t), captured.size(), out);
    fclose(out);
    return 0;
}
