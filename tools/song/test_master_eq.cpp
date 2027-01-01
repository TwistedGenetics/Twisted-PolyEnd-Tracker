// Twisted (TG-121): the Master EQ in exports: each band where it should be, nothing when all are at 0, both sides alike, no wrap
#include "MasterEq.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static double level(MasterEq& q, double hz, int amp) { std::vector<int16_t> v(2 * 44100); for (int i = 0; i < 44100; i++) v[2 * i] = v[2 * i + 1] = (int16_t)lround(amp * sin(6.283185307 * hz * i / 44100)); for (int i = 0; i < 44100; i += 128) q.process(&v[2 * i], std::min(128, 44100 - i)); double s = 0, c = 0; for (int i = 22050; i < 44100; i++) { CHECK(v[2 * i] == v[2 * i + 1]); s += v[2 * i] * sin(6.283185307 * hz * i / 44100); c += v[2 * i] * cos(6.283185307 * hz * i / 44100); } return 20 * log10(2 * hypot(s, c) / 22050 / amp); }
int main()
{
    MasterEq q; const float none[5] = { 0, 0, 0, 0, 0 }; CHECK(!q.start(none, 44100)); int16_t x[6] = { 1, -2, 32767, -32768, 5, 6 }, y[6]; std::copy(x, x + 6, y); q.process(y, 3); CHECK(std::equal(x, x + 6, y));
    for (int b = 0; b < 5; b++) for (float set : { -1.0f, -0.5f, 0.25f, 1.0f }) { float s[5] = {}; s[b] = set; for (int k = 0; k < 5; k++) { CHECK(q.start(s, 44100)); const double hz = k == 0 ? 116 : MasterEq::kHz[k], db = level(q, hz, 4000); if (k == b) CHECK(std::fabs(db - 12 * set) < 0.25); else CHECK(std::fabs(db) < std::fabs(12 * set) * 0.42); } }
    const float all[5] = { 1, 1, 1, 1, 1 }; CHECK(q.start(all, 44100)); std::vector<int16_t> v(20000); for (size_t i = 0; i < v.size(); i++) v[i] = i / 200 % 2 ? 32767 : -32768; q.process(v.data(), 10000); long jumps = 0; for (size_t i = 2; i < v.size(); i++) jumps += std::abs(v[i] - v[i - 2]) > 40000; CHECK(jumps < 400); // it clips, it does not wrap
    puts("master EQ in exports: passed");
}
