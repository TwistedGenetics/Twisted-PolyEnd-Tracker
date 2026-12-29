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
extern void twDisable();
void disableAudioInterrupt() { twDisable(); }
// Between the left and the right start the interrupt is let in again (enable does not nest): an audio block that is due
// is rendered there. pendingAt: at which enable, -1 never.
static int enables = 0, pendingAt = -1, depth = 0;
static bool nesting = false;
static void audioBlock();
void enableAudioInterrupt()
{
    if (nesting && depth > 0)
        depth--;
    if (nesting && depth > 0)
        return;
    if (pendingAt >= 0 && enables++ == pendingAt)
    {
        pendingAt = -1;
        audioBlock();
    }
}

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
static std::vector<int16_t> out[2];
static int now = 0;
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
    out[now].insert(out[now].end(), block->data, block->data + AUDIO_BLOCK_SAMPLES);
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


// Twisted: D6. Plays a stereo sample as the firmware does (two players, the right one taking its points from the left),
// retriggers it, and writes both channels. render_stereo out.i16 blocks nesting(0/1) idleRight(0/1) mode len interrupt note:block[:n] ...
//   interrupt: -1, or the place inside a start at which an audio block is due (a note from a pad or MIDI, not a song)
void twDisable() { depth++; }
static AudioPlayMemory voice[2];
static FakeTimer timer;
static void audioBlock()
{
    for (now = 0; now < 2; now++)
    {
        const int before = transmits;
        voice[now].update();
        if (transmits == before)
            out[now].insert(out[now].end(), AUDIO_BLOCK_SAMPLES, 0);
    }
    timer.t += 2902;
}
int main(int argc, char** argv)
{
    if (argc < 8) return 2;
    const int blocks = atoi(argv[2]);
    nesting = atoi(argv[3]) != 0;
    memset(static_cast<void*>(&mtProject), 0, sizeof(mtProject));
    strInstrument& in = mtProject.instrument[0];
    in.isActive = 1; in.playMode = (uint8_t)atoi(argv[4]); in.loopPoint1 = 20000; in.loopPoint2 = 40000; in.endPoint = 65535; in.volume = 100; in.panning = 50;
    in.granular.grainLength = 441; in.granular.currentPosition = 20000; mtProject.values.globalTempo = 170.0f;
    const uint32_t length = (uint32_t)atoi(argv[5]);
    const int interrupt = atoi(argv[6]);
    // both channels hold the same sound, so that any difference between them is a difference in time
    left = right = makeSample(length, 1);
    in.sample.length = length; in.sample.address = left.data();
    if (in.playMode == playModeSlice || in.playMode == playModeBeatSlice) { in.sliceNumber = 8; for (int i = 0; i < 8; i++) in.slices[i] = (uint16_t)(65535 * i / 8); }
    mtProject.sampleMemory[0].address[0] = left.data(); mtProject.sampleMemory[0].address[1] = right.data(); mtProject.sampleMemory[0].isStereo = true;
    AudioPlayMemory::initNotesLookup(false); AudioPlayMemory::initGranularShapeLookup();
    for (int c = 0; c < 2; c++)
    {
        voice[c].init(&timer, c, 0); voice[c].setSamplePointsSource(c ? &voice[0] : nullptr); voice[c].setInterpolationEnable(true);
        voice[c].envelopeReleaseNoteOn(mtAudioEngineConstans::RELEASE_NOTE_ON_VAL);
        voice[c].envelopeDelay(0); voice[c].envelopeAttack(0); voice[c].envelopeHold(0); voice[c].envelopeDecay(0); voice[c].envelopeSustain(1); voice[c].envelopeRelease(30);
    }
    for (int b = 0; b < blocks; b++)
    {
        for (int a = 7; a < argc; a++)
        {
            int note, at, off = 0;
            if (sscanf(argv[a], "%d:%d:%d", &note, &at, &off) < 2 || at != b) continue;
            enables = 0; pendingAt = off ? interrupt : -1; // off=1: this start meets an audio block
            disableAudioInterrupt();
            for (int c = 0; c < 2; c++)
                if (note >= 0) voice[c].envelopeNoteOn(0, (int8_t)note); else { voice[c].envelopeNoteOff(); }
            depth = nesting ? 1 : 0;
            enableAudioInterrupt();
            depth = 0; pendingAt = -1;
        }
        audioBlock();
    }
    if (allocFails) return 3;
    FILE* f = fopen(argv[1], "wb");
    for (size_t i = 0; i < out[0].size(); i++) { fwrite(&out[0][i], 2, 1, f); fwrite(&out[1][i], 2, 1, f); }
    return fclose(f);
}
