// Twisted (TG-111): the waves CRAFTY makes of a wavetable file. Built with the loader of v1.22.0 and with this tree's
// (run_bank_tests.sh): both must print the same, for every kind of file.   wave_test <scratch folder>
#include VOICE
#include "mock_fs.h"
unsigned testMs = 0;
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}
static void le(std::vector<uint8_t>& v, uint32_t x, int n) { for (int i = 0; i < n; i++) v.push_back(x >> (8 * i)); }
int main(int, char** a)
{
    MockFs fs(a[1]);
    uint32_t rng = 1;
    auto rnd = [&] { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    int n = 0, loaded = 0;
    for (int bits : { 8, 16, 24, 32, -32, 12 })
        for (int ch : { 1, 2 })
            for (int len : { 7, 8, 100, 256, 600, 2047, 2048, 2049, 4096, 20480, 524288 })
                for (int clm : { 0, 256, 2048, 5000 })
                    for (int kind = 0; kind < 3; kind++) // a sound, silence, cut short
                    {
                        const int bytes = std::abs(bits) / 8;
                        std::vector<uint8_t> v;
                        for (char c : std::string("RIFF")) v.push_back(c);
                        le(v, 0, 4);
                        for (char c : std::string("WAVEfmt ")) v.push_back(c);
                        le(v, 16, 4); le(v, bits < 0 ? 3 : 1, 2); le(v, ch, 2); le(v, 44100, 4); le(v, 44100 * bytes * ch, 4); le(v, bytes * ch, 2); le(v, std::abs(bits), 2);
                        if (clm) { for (char c : std::string("clm ")) v.push_back(c); char t[17]; std::snprintf(t, 17, "<!>%-13d", clm); le(v, 16, 4); for (int i = 0; i < 16; i++) v.push_back(t[i]); }
                        for (char c : std::string("data")) v.push_back(c);
                        le(v, len * bytes * ch, 4);
                        for (int i = 0; i < len * ch; i++)
                        {
                            const float x = kind == 1 ? 0.0f : std::sin(i * 0.013f) * 0.6f + (rnd() % 1000) * 0.0003f;
                            if (bits < 0) { uint32_t u; std::memcpy(&u, &x, 4); le(v, u, 4); }
                            else if (bits == 8) v.push_back(kind == 1 ? 128 : 128 + int(x * 100));
                            else le(v, uint32_t(int32_t(x * float(1u << (std::abs(bits) - 2)))), bytes);
                        }
                        if (kind == 2) v.resize(v.size() * 2 / 3);
                        const std::string p = std::string(a[1]) + "/w.wav";
                        FILE* f = fopen(p.c_str(), "wb"); fwrite(v.data(), 1, v.size(), f); fclose(f);
                        static int16_t out[5][CR_WT_N];
                        std::memset(out, 0, sizeof out);
                        const bool ok = polysynth::readTableWaves(&fs, "/w.wav", out);
                        uint32_t h = 2166136261u;
                        for (auto& w : out) for (int16_t s : w) h = (h ^ uint16_t(s)) * 16777619u;
                        std::printf("%d %d %d %d %d: %d %08x\n", bits, ch, len, clm, kind, ok, ok ? h : 0);
                        n++; loaded += ok;
                    }
    std::fprintf(stderr, "%d files, %d loaded\n", n, loaded);
}
