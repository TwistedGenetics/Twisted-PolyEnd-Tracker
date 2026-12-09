// Twisted: the master section of the audio graph on the emulated Cortex-M7, built from the tree with the
// firmware's compiler and options: MixerAndFxs<8> as the firmware builds it (the two send mixers, the
// delay, the reverb, the track and send mixers, their level meters) and the two output limiters, wired
// as audioEngine wires them. Sources stand in for the line input, two tracks and a synth part.
// Each case runs a schedule of blocks (sound, its tails, then silence) and prints a 64-bit hash of every
// output sample, meter reading and reverb activity flag per phase, and the instructions per block in
// each phase. Two builds are bit-exact when every hash matches.
// the objects' own state is compared too, at the end of every phase (not only what reaches the output)
#define private public
#define protected public
#include "MixerAndFxs.h"
#include "effect_limiter.h"
#undef private
#undef protected
#include "mtStructs.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
strMtProject mtProject; // the firmware defines it with the project code
extern "C" void tw_timer_start(void);
extern "C" uint32_t tw_timer_now(void);

static uint32_t rng = 1;
static int16_t noise(int amp) { rng = rng * 1664525u + 1013904223u; return (int16_t)((int32_t)(rng >> 16) % (amp + 1) - amp / 2); }

// a source with two outputs (left, right); silent sources transmit nothing, as an idle voice does
class TwSource : public AudioStream
{
  public:
    TwSource() : AudioStream(0, nullptr) {}
    int mode = 0; // 0 nothing, 1 zeros, 2 tone, 3 noise
    int amp = 8000;
    uint32_t ph = 0, inc = 0x01000000u;
    void update() override
    {
        if (mode == 0)
            return;
        audio_block_t* l = allocate();
        audio_block_t* r = allocate();
        if (l == nullptr || r == nullptr)
        {
            if (l) release(l);
            if (r) release(r);
            return;
        }
        for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
        {
            int16_t a = 0, b = 0;
            if (mode == 2)
            {
                ph += inc;
                const int32_t tri = (int32_t)(ph >> 16) - 32768; // a saw, then scaled
                a = (int16_t)(tri * amp / 32768);
                b = (int16_t)(-a / 2);
            }
            else if (mode == 3)
            {
                a = noise(amp);
                b = noise(amp);
            }
            l->data[i] = a;
            r->data[i] = b;
        }
        transmit(l, 0);
        transmit(r, 1);
        release(l);
        release(r);
    }
};

class TwSink : public AudioStream
{
  public:
    TwSink() : AudioStream(2, q) {}
    uint64_t h = 1469598103934665603ull;
    void mix(uint32_t u) { h = (h ^ u) * 1099511628211ull; }
    void update() override
    {
        for (int c = 0; c < 2; c++)
        {
            audio_block_t* b = receiveReadOnly(c);
            if (b == nullptr)
            {
                mix(0xDEADu + (uint32_t)c);
                continue;
            }
            for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i += 2)
            {
                uint32_t u;
                __builtin_memcpy(&u, &b->data[i], 4);
                mix(u);
            }
            release(b);
        }
    }

  private:
    audio_block_t* q[2];
};

// construction order is update order, as in the firmware: the sources, the mixer and effects, the output
static TwSource lineIn, track0, track1, synth0;
static MixerAndFxs<8> mfx;
static AudioEffectLimiter limiter[2];
static TwSink sink;
__attribute__((aligned(32))) static audio_block_t pool[80];

static void connect(AudioStream& s, int so, AudioStream& d, int di) { new AudioConnection(&s, (unsigned char)so, &d, (unsigned char)di); }

int main()
{
    using M = MixerAndFxs<8>;
    printf("graph bench\n");
    AudioStream::initialize_memory(pool, 80);
    auto* rev = mfx.getPreFxMixer(M::FxType::kReverb);
    auto* del = mfx.getPreFxMixer(M::FxType::kDelay);
    // line input (audioEngine::connectInputToMixer)
    connect(lineIn, 0, *del, 8);
    connect(lineIn, 1, *del, 9);
    connect(lineIn, 0, *rev, 8);
    connect(lineIn, 1, *rev, 9);
    connect(lineIn, 0, *mfx.getTracksAndSendsMixer(MixerAndFxChannelType::kLeft), 3);
    connect(lineIn, 1, *mfx.getTracksAndSendsMixer(MixerAndFxChannelType::kRight), 3);
    // two tracks (connectVoiceToMixer, IMX)
    TwSource* tr[2] = { &track0, &track1 };
    for (int t = 0; t < 2; t++)
    {
        connect(*tr[t], 0, *mfx.getTracksMixer(MixerAndFxChannelType::kLeft), t);
        connect(*tr[t], 1, *mfx.getTracksMixer(MixerAndFxChannelType::kRight), t);
        connect(*tr[t], 0, *rev, t);
        connect(*tr[t], 1, *rev, 8 + 2 + t);
        connect(*tr[t], 0, *del, t);
        connect(*tr[t], 1, *del, 8 + 2 + t);
    }
    // a synth part (connectSynthToMixer): its post-fader output to the track mixers, its sends
    connect(synth0, 0, *mfx.getTracksMixer(MixerAndFxChannelType::kLeft), 8);
    connect(synth0, 1, *mfx.getTracksMixer(MixerAndFxChannelType::kRight), 8);
    connect(synth0, 0, *del, 2 + 2 * 8);
    connect(synth0, 1, *rev, 2 + 2 * 8);
    // the output (connectMixerToOutput): the send mixers into the limiters
    connect(*mfx.getTracksAndSendsMixer(MixerAndFxChannelType::kLeft), 0, limiter[0], 0);
    connect(*mfx.getTracksAndSendsMixer(MixerAndFxChannelType::kRight), 0, limiter[1], 0);
    connect(limiter[0], 0, sink, 0);
    connect(limiter[1], 0, sink, 1);

    mtProject.values.limiterMode = limiterModeSubtle;
    mtProject.values.limiterAttack = 100;
    mtProject.values.limiterRelease = 300.0f;
    mtProject.values.limiterThreshold = 30000;
    mtProject.values.limiterSidechain = 0;
    for (auto& l : limiter)
    {
        l.begin();
        l.unblockUpdate();
    }
    M::FxType fx[2] = { M::FxType::kReverb, M::FxType::kDelay };
    for (auto f : fx)
        for (int ch = 0; ch < 21; ch++)
            mfx.getPreFxMixer(f)->gain(ch, 0.0f);

    tw_timer_start();
    uint64_t total = 0;
    // the cases: reverb and delay settings, how the sends are used, how long the silence is
    for (int c = 0; c < TW_GRAPH_CASES; c++)
    {
        rng = 0x9E3779B9u * (uint32_t)(c + 1);
        const bool pingpong = (c & 1) != 0;
        const float fb = (c % 3 == 0) ? 0.85f : (c % 3 == 1) ? 0.4f : 0.0f;
        mfx.getDelay()->begin(fb, 150 + 37 * c, pingpong, false, 0, 0.3f + 0.05f * (float)(c % 5));
        mfx.getPolyverb()->reset();
        mfx.getPolyverb()->setTime(0.3f + 0.1f * (float)(c % 7));
        mfx.getPolyverb()->setDamp(0.1f + 0.1f * (float)(c % 4));
        mfx.getPolyverb()->SetPredelayLength(0.1f * (float)(c % 3));
        mfx.getPolyverb()->SetDiffusion(0.625f);
        const float sendR = (c % 4 == 3) ? 0.0f : 0.6f, sendD = (c % 5 == 4) ? 0.0f : 0.5f;
        rev->gain(0, sendR);
        rev->gain(10, sendR);
        del->gain(0, sendD);
        del->gain(10, sendD);
        rev->gain(18, sendR * 0.5f);
        del->gain(18, sendD * 0.5f);
        // line input: 0 normally (sends at 0), in two cases a quiet noise sent to the reverb
        const bool lineNoise = (c % 6 == 5);
        rev->gain(8, lineNoise ? 0.3f : 0.0f);
        rev->gain(9, lineNoise ? 0.3f : 0.0f);
        lineIn.mode = lineNoise ? 3 : 1;
        lineIn.amp = 6;
        // phases: sound, tail (the sends' tails), silence, a parameter change in the silence, sound, silence
        struct Phase { const char* name; int blocks; int t0, t1, s0; };
        const Phase ph[] = {
            { "sound", 60, 2, 3, 2 },
            { "tail", 1200, 0, 0, 0 },
            { "silence", 1400, 0, 0, 0 },
            { "change", 4, 0, 0, 0 },
            { "sound2", 30, 3, 0, 0 },
            { "silence2", 2400, 0, 0, 0 },
        };
        for (const Phase& p : ph)
        {
            track0.mode = p.t0;
            track1.mode = p.t1;
            synth0.mode = p.s0;
            track0.inc = 0x00900000u + 0x00010000u * (uint32_t)c;
            if (p.name[0] == 'c')
            {
                // in the silence: the delay's mode and the reverb's time change (the state they keep must not)
                mfx.getDelay()->setPingpongEnable(!pingpong);
                mfx.getPolyverb()->setTime(0.5f);
            }
            sink.h = 1469598103934665603ull;
            const uint32_t t0 = tw_timer_now();
            for (int b = 0; b < p.blocks; b++)
            {
                AudioStream::update_all();
                for (int ch = 0; ch < 2; ch++)
                {
                    auto* rms = mfx.getPolyverbRMS(ch ? MixerAndFxChannelType::kRight : MixerAndFxChannelType::kLeft);
                    auto* drms = mfx.getDelayRMS(ch ? MixerAndFxChannelType::kRight : MixerAndFxChannelType::kLeft);
                    if ((b & 15) == 15)
                    {
                        float v = rms->available() ? rms->read() : -1.0f, w = drms->available() ? drms->read() : -1.0f;
                        uint32_t u;
                        __builtin_memcpy(&u, &v, 4);
                        sink.mix(u);
                        __builtin_memcpy(&u, &w, 4);
                        sink.mix(u);
                    }
                }
                if ((b & 31) == 31)
                {
                    sink.mix(mfx.getPolyverb()->isActive() ? 1u : 0u);
                    for (auto& l : limiter)
                    {
                        float g = l.isAvailableGainToGet() ? l.getAverageGainChange() : -1.0f;
                        uint32_t u;
                        __builtin_memcpy(&u, &g, 4);
                        sink.mix(u);
                    }
                }
            }
            const uint32_t t = tw_timer_now() - t0;
            total += t;
            {
                // the state the next sound starts from: the reverb's filters, pointers and LFO, the delay's
                // filters, position and silence count, the limiters' gains and histories
                auto& R = mfx.polyverb.reverb;
                auto mixf = [&](float v) { uint32_t u; __builtin_memcpy(&u, &v, 4); sink.mix(u); };
                mixf(R.lp_decay_0_);
                mixf(R.lp_decay_1_);
                mixf(R.lp_decay_2_);
                mixf(R.last_update_delta_);
                sink.mix((uint32_t)R.engine_.write_ptr_);
                sink.mix((uint32_t)R.engine_.write_ptr2_);
                mixf(R.engine_.lfo_[1].y0_);
                mixf(R.engine_.lfo_[1].y1_);
                auto& D = *mfx.getDelay();
                sink.mix(D.headIdx);
                sink.mix((uint32_t)D.silentSamplesCount);
                sink.mix((uint32_t)(D.lastFilterInLeft ^ D.lastFilterInRight ^ D.lastFilterInMono));
                sink.mix((uint32_t)(D.lastFilterOutLeft ^ D.lastFilterOutRight ^ D.lastFilterOutMono));
                for (auto& l : limiter)
                {
                    mixf(l.g);
                    sink.mix(l.xpeak);
                    mixf(l.sumGain);
                    for (int i = 0; i < LIMITER_DELAY; i++)
                        sink.mix((uint32_t)(uint16_t)l.inputStorageBuffer[i] | ((uint32_t)(uint16_t)l.outputStorageBuffer[i] << 16));
                }
            }
            printf("case %d %s: hash %08lx%08lx, %lu instructions per block\n", c, p.name, (unsigned long)(sink.h >> 32),
                   (unsigned long)sink.h, (unsigned long)((uint64_t)t * 40u / (uint64_t)p.blocks));
            fflush(stdout);
        }
    }
#ifdef TW_GRAPH_PARTS
    // where the idle block's time goes: the same silence with one object held off at a time (information only)
    {
        auto run = [&](const char* name) {
            const uint32_t t0 = tw_timer_now();
            for (int b = 0; b < 200; b++)
                AudioStream::update_all();
            printf("idle, %s: %lu instructions per block\n", name, (unsigned long)((uint64_t)(tw_timer_now() - t0) * 40u / 200u));
        };
        track0.mode = track1.mode = synth0.mode = 0;
        run("everything");
        mfx.getPolyverb()->blockUpdate();
        run("reverb held");
        mfx.getPolyverb()->unblockUpdate();
        mfx.getDelay()->blockUpdate();
        run("delay held");
        mfx.getDelay()->unblockUpdate();
        for (auto& l : limiter)
            l.blockUpdate();
        run("limiters held");
        for (auto& l : limiter)
            l.unblockUpdate();
    }
#endif
    printf("total: %lu million instructions\n", (unsigned long)(total * 40u / 1000000u));
    return 0;
}
