// Twisted: the sample tracks' voice chains on the emulated Cortex-M7, built from the tree with the firmware's
// compiler and options. Eight tracks wired as audioEngine wires them on the Tracker+ (AudioVoice, IMX):
// per channel bit depth -> filter -> amplifier -> panning amplifier, the amplifier into a level meter and
// the limiter's side-chain mux, the filter into the reverb and delay sends, the panning amplifier into
// the track mixer and the USB stream (a hashing sink here), then MixerAndFxs<8> and the output limiters.
// A source stands in for each AudioPlayMemory: sound, a release, then what an idle voice sends (a block
// of zeros, marked silent where the tree has the mark, as AudioPlayMemory::envelopeUpdate marks it).
// Each phase's hash covers every output sample, the meters and every object's state at the phase's end.
#define private public
#define protected public
#include "MixerAndFxs.h"
#include "effect_limiter.h"
#include "effect_bitDepth.h"
#include "filter_variable.h"
#include "amplifier.h"
#include "analyze_rms.h"
#include "mux.h"
#undef private
#undef protected
#include "mtStructs.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
strMtProject mtProject;
extern "C" void tw_timer_start(void);
extern "C" uint32_t tw_timer_now(void);

static uint32_t rng = 1;
static int16_t noise(int amp) { rng = rng * 1664525u + 1013904223u; return (int16_t)((int32_t)(rng >> 16) % (amp + 1) - amp / 2); }

class TwVoice : public AudioStream
{
  public:
    TwVoice() : AudioStream(0, nullptr) {}
    int mode = 0; // 0 idle, 2 tone, 3 noise
    int amp = 8000, ampEnd = 8000; // a release: amp falls to ampEnd over the phase
    uint32_t ph = 0, inc = 0x01000000u;
    void update() override
    {
        audio_block_t* b = allocate();
        if (b == nullptr)
            return;
        if (mode == 0)
        {
            memset(b->data, 0, sizeof(b->data));
#ifdef AUDIO_HAS_SILENT_MARK
            markSilent(b);
#endif
        }
        else
        {
            for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
            {
                ph += inc;
                b->data[i] = mode == 2 ? (int16_t)(((int32_t)(ph >> 16) - 32768) * amp / 32768) : noise(amp);
            }
            if (amp > ampEnd)
                amp -= (amp - ampEnd) / 8 + 1;
        }
        transmit(b, 0);
        release(b);
    }
};

template<int N>
class TwSink : public AudioStream
{
  public:
    TwSink() : AudioStream(N, q) {}
    uint64_t h = 1469598103934665603ull;
    void mix(uint32_t u) { h = (h ^ u) * 1099511628211ull; }
    void update() override
    {
        for (int c = 0; c < N; c++)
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
    audio_block_t* q[N];
};

constexpr int kTracks = 8;
struct Chain
{
    TwVoice src;
    AudioBitDepth bits;
    AudioFilterStateVariable filter;
    AudioAmplifier amp, pan;
    AudioAnalyzeRMS rms;
};
// construction order is update order, as in the firmware: voices first, then the mixer and effects
static Chain chain[kTracks][2];
static MixerAndFxs<8> mfx;
static AudioMux sideMux[2];
static AudioEffectLimiter limiter[2];
static TwSink<2> sink;
static TwSink<2 * kTracks> usb;
__attribute__((aligned(32))) static audio_block_t pool[80];

static void connect(AudioStream& s, int so, AudioStream& d, int di) { new AudioConnection(&s, (unsigned char)so, &d, (unsigned char)di); }

template<int N>
static void mixGains(TwSink<2>& k, AudioMixer<N>* m)
{
    for (int i = 0; i < N; i++)
    {
        k.mix((uint32_t)m->multiplier[i]);
        k.mix((uint32_t)m->previousMultiplier[i]);
    }
}

int main()
{
    using M = MixerAndFxs<8>;
    printf("voice bench\n");
    AudioStream::initialize_memory(pool, 80);
    AudioFilterStateVariable::initCutoffLookup();
    auto* rev = mfx.getPreFxMixer(M::FxType::kReverb);
    auto* del = mfx.getPreFxMixer(M::FxType::kDelay);
    for (int t = 0; t < kTracks; t++)
    {
        for (int c = 0; c < 2; c++)
        {
            Chain& v = chain[t][c];
            connect(v.src, 0, v.bits, 0);   // AudioVoice::AudioVoice
            connect(v.bits, 0, v.filter, 0);
            connect(v.filter, 0, v.amp, 0);
            connect(v.amp, 0, v.pan, 0);
            connect(v.amp, 0, v.rms, 0);
            connect(v.pan, 0, *mfx.getTracksMixer(c ? MixerAndFxChannelType::kRight : MixerAndFxChannelType::kLeft), t); // connectVoiceToMixer
            connect(v.filter, 0, *rev, c ? kTracks + 2 + t : t);
            connect(v.filter, 0, *del, c ? kTracks + 2 + t : t);
            connect(v.amp, 0, sideMux[c], t); // connectVoiceToOutput
            connect(v.pan, 0, usb, 2 * t + c);
        }
    }
    connect(*mfx.getTracksAndSendsMixer(MixerAndFxChannelType::kLeft), 0, limiter[0], 0);
    connect(*mfx.getTracksAndSendsMixer(MixerAndFxChannelType::kRight), 0, limiter[1], 0);
    connect(sideMux[0], 0, limiter[0], 1);
    connect(sideMux[1], 0, limiter[1], 1);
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

    // a track's settings: filter on/off, type, cutoff, resonance, overdrive, bit depth, volume, pan, sends
    auto setTrack = [&](int c, int t, int variant) {
        const int k = (c * 7 + t * 3 + variant) % 12;
        for (int ch = 0; ch < 2; ch++)
        {
            Chain& v = chain[t][ch];
            if (k % 3 == 0)
                v.filter.disconnect();
            else
                v.filter.connect();
            v.filter.setType((uint8_t)(k % 3));
            v.filter.setCutoff(0.15f + 0.07f * (float)k);
            v.filter.resonance(0.7f + 0.35f * (float)(k % 5));
            v.filter.setOverdriveAmount((k % 4 == 1) ? (uint8_t)(10 + 9 * k) : 0);
            v.bits.setBitDepth((k % 5 == 2) ? 8 : 16);
            v.amp.gain((k % 6 == 5) ? 1.0f : (k % 6 == 4) ? 0.0f : 0.3f + 0.06f * (float)k);
            const float panL = 0.5f + 0.04f * (float)(k - 6);
            v.pan.gain(ch ? 1.0f - panL : panL);
            const float sR = (k % 4 == 3) ? 0.0f : 0.2f + 0.05f * (float)(k % 5);
            const float sD = (k % 5 == 4) ? 0.0f : 0.15f + 0.04f * (float)(k % 4);
            rev->gain(ch ? kTracks + 2 + t : t, sR);
            del->gain(ch ? kTracks + 2 + t : t, sD);
            mfx.getTracksMixer(ch ? MixerAndFxChannelType::kRight : MixerAndFxChannelType::kLeft)->gain(t, (k % 7 == 6) ? 0.0f : 0.9f);
        }
    };

    tw_timer_start();
    uint64_t total = 0;
    for (int c = 0; c < TW_VOICE_CASES; c++)
    {
        rng = 0x9E3779B9u * (uint32_t)(c + 1);
        mfx.getDelay()->begin((c % 3 == 0) ? 0.7f : 0.3f, 120 + 41 * c, (c & 1) != 0, false, 0, 0.4f);
        mfx.getPolyverb()->reset();
        mfx.getPolyverb()->setTime(0.3f + 0.1f * (float)(c % 6));
        mfx.getPolyverb()->setDamp(0.2f);
        mfx.getPolyverb()->SetDiffusion(0.625f);
        sideMux[0].setOut((uint8_t)(c % kTracks));
        sideMux[1].setOut((uint8_t)((c + 3) % kTracks));
        for (int t = 0; t < kTracks; t++)
            setTrack(c, t, 0);
        // phases: sound on some tracks, its release, a long idle (tails settle), settings changed while idle,
        // idle again, sound on other tracks, idle
        struct Phase { const char* name; int blocks; uint8_t playing; int mode; bool release; int change; };
        const Phase ph[] = {
            { "sound", 40, 0x0F, 2, false, 0 },
            { "release", 24, 0x0F, 2, true, 0 },
            { "idle", 700, 0x00, 0, false, 0 },
            { "change", 6, 0x00, 0, false, 1 },
            { "idle2", 300, 0x00, 0, false, 0 },
            { "sound2", 30, 0xFC, 3, false, 0 },
            { "idle3", 500, 0x00, 0, false, 0 },
            { "cutoff", 8, 0x00, 0, false, 2 },
            { "idle4", 200, 0x00, 0, false, 0 },
        };
        for (const Phase& p : ph)
        {
            for (int t = 0; t < kTracks; t++)
                for (int ch = 0; ch < 2; ch++)
                {
                    TwVoice& s = chain[t][ch].src;
                    s.mode = (p.playing >> t) & 1 ? p.mode : 0;
                    s.inc = 0x00700000u + 0x00050000u * (uint32_t)(t + 3 * ch + c);
                    if (!p.release)
                        s.amp = s.ampEnd = 6000 + 500 * t;
                    else
                        s.ampEnd = 0;
                }
            if (p.change == 1)
                for (int t = 0; t < kTracks; t++)
                    setTrack(c, t, 5);
            if (p.change == 2) // only the filters' cutoff and resonance move, as a filter envelope would move them
                for (int t = 0; t < kTracks; t++)
                    for (int ch = 0; ch < 2; ch++)
                    {
                        chain[t][ch].filter.setCutoff(0.2f + 0.09f * (float)((t + c) % 8));
                        chain[t][ch].filter.resonance(0.8f + 0.3f * (float)(t % 3));
                    }
            sink.h = usb.h = 1469598103934665603ull;
            const uint32_t t0 = tw_timer_now();
            for (int b = 0; b < p.blocks; b++)
            {
                AudioStream::update_all();
                if ((b & 15) == 15)
                    for (int t = 0; t < kTracks; t++)
                        for (int ch = 0; ch < 2; ch++)
                        {
                            AudioAnalyzeRMS& r = chain[t][ch].rms;
                            float v = r.available() ? r.read() : -1.0f;
                            uint32_t u;
                            __builtin_memcpy(&u, &v, 4);
                            sink.mix(u);
                        }
            }
            const uint32_t el = tw_timer_now() - t0;
            total += el;
            sink.mix((uint32_t)(usb.h >> 32));
            sink.mix((uint32_t)usb.h);
            // every object's state at the phase's end
            for (int t = 0; t < kTracks; t++)
                for (int ch = 0; ch < 2; ch++)
                {
                    Chain& v = chain[t][ch];
                    auto& f = v.filter;
                    const uint32_t st[] = { (uint32_t)f.state_inputprev, (uint32_t)f.state_lowpass, (uint32_t)f.state_bandpass,
                                            (uint32_t)f.state_outputprev, (uint32_t)f.lastupdate_fmult, (uint32_t)f.lastupdate_damp,
                                            (uint32_t)f.lastEnabled, (uint32_t)f.lastFilterType, (uint32_t)v.amp.previousMultiplier,
                                            (uint32_t)v.pan.previousMultiplier, (uint32_t)v.rms.accum, (uint32_t)(v.rms.accum >> 32),
                                            (uint32_t)v.rms.count };
                    for (uint32_t s : st)
                        sink.mix(s);
                }
            for (int ch = 0; ch < 2; ch++)
            {
                const MixerAndFxChannelType mc = ch ? MixerAndFxChannelType::kRight : MixerAndFxChannelType::kLeft;
                mixGains(sink, mfx.getTracksMixer(mc));
                mixGains(sink, mfx.getTracksAndSendsMixer(mc));
            }
            mixGains(sink, rev);
            mixGains(sink, del);
            {
                auto& R = mfx.polyverb.reverb;
                auto mixf = [&](float v) { uint32_t u; __builtin_memcpy(&u, &v, 4); sink.mix(u); };
                mixf(R.lp_decay_0_);
                mixf(R.lp_decay_1_);
                mixf(R.lp_decay_2_);
                sink.mix((uint32_t)R.engine_.write_ptr_);
                auto& D = *mfx.getDelay();
                sink.mix(D.headIdx);
                sink.mix((uint32_t)D.silentSamplesCount);
                for (auto& l : limiter)
                {
                    mixf(l.g);
                    sink.mix(l.xpeak);
                    for (int i = 0; i < LIMITER_DELAY; i++)
                        sink.mix((uint32_t)(uint16_t)l.inputStorageBuffer[i] | ((uint32_t)(uint16_t)l.outputStorageBuffer[i] << 16));
                }
            }
#ifdef TW_VOICE_DEBUG
            for (int t = 0; t < kTracks; t++)
                for (int ch = 0; ch < 2; ch++)
                {
                    auto& f = chain[t][ch].filter;
                    if (f.isEnabled && (f.state_inputprev | f.state_lowpass | f.state_bandpass))
                        printf("  t%d.%d filter type %d state %ld %ld %ld\n", t, ch, f.filterType, (long)f.state_inputprev, (long)f.state_lowpass, (long)f.state_bandpass);
                }
#endif
            printf("case %d %s: hash %08lx%08lx, %lu instructions per block\n", c, p.name, (unsigned long)(sink.h >> 32),
                   (unsigned long)sink.h, (unsigned long)((uint64_t)el * 40u / (uint64_t)p.blocks));
            fflush(stdout);
        }
    }
    printf("total: %lu million instructions\n", (unsigned long)(total * 40u / 1000000u));
    return 0;
}
