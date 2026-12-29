// Twisted: the clean-up tools (TG-064, 066, 067, 068) on a computer: the same source as in the firmware.
#include "../../core/effector/sampleTools.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace sampletools;
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
typedef std::vector<int16_t> V;
static V sine(double hz, double amp, int n, double dc = 0) { V v(n); for (int i = 0; i < n; i++) v[i] = toPcm((float)(amp * sin(6.283185307 * hz * i / 44100) + dc)); return v; }
static V drums(int n) { // hard hits with noise, and a bass drum
    V v(n); srand(3);
    for (int i = 0; i < n; i++) { const int t = i % 5512; const double a = exp(-t / 900.0);
        v[i] = toPcm((float)(a * (15000 * ((rand() % 2001) / 1000.0 - 1) + 14000 * sin(6.2832 * 60 * t / 44100)))); }
    return v;
}
static int repairs(const V& x, V& y, int sens, int width = 24) { y = x; Click c; uint32_t p = 0; int n = 0;
    while (findClick(x.data(), x.size(), p, x.size(), sens, width, c)) { repairClick(x.data(), y.data(), x.size(), c); p = c.last + 2; n++; } return n; }
static int worst(const V& a, const V& b) { int w = 0; for (size_t i = 0; i < a.size(); i++) w = std::max(w, absolute(a[i] - b[i])); return w; }
int main()
{
    { // TG-067
        V x = sine(441, 8000, 44100, 3000), y(x.size()), clean = sine(441, 8000, 44100);
        DcRemover d; d.start(x.data(), x.size(), 0, 44100); for (size_t i = 0; i < x.size(); i += 700) d.process(&x[i], &y[i], std::min<size_t>(700, x.size() - i));
        CHECK("DC: the offset goes, the sound stays to 1 step", worst(y, clean) <= 1 && fabsf(mean(y.data(), y.size())) < 0.6f);
        V z = sine(441, 8000, 44100); d.start(z.data(), z.size(), 0, 44100); d.process(z.data(), y.data(), z.size());
        CHECK("DC: a clean sample is returned as it was", y == z);
        V r(88200), q(88200); for (int i = 0; i < 88200; i++) r[i] = toPcm(8000 * sinf(6.2832f * 441 * i / 44100) + i * 0.1f);
        d.start(r.data(), r.size(), 5, 44100); d.process(r.data(), q.data(), r.size());
        CHECK("DC: Low cut follows a drifting offset", fabsf(mean(q.data(), 22050)) < 300 && fabsf(mean(&q[66150], 22050)) < 300 && absolute(q[0]) < 700);
        V full(100, 32767); full[0] = -32768; d.start(full.data(), full.size(), 0, 44100); d.process(full.data(), full.data(), full.size());
        CHECK("DC: no wrap at full scale", full[0] == -32768);
    }
    { // TG-068
        V x = sine(441, 8000, 20000); x.resize(60000, 3); x[59000] = -4; const int16_t* p[2] = { x.data(), x.data() };
        CHECK("tail: silence and hiss go, 'keep' stays", tailLength(p, 1, 60000, 32, 882) > 20800 && tailLength(p, 1, 60000, 32, 882) <= 20882);
        CHECK("tail: a quieter threshold keeps the late sound", tailLength(p, 1, 60000, 3, 0) == 59001);
        V b = x; b[40000] = 900; const int16_t* st[2] = { x.data(), b.data() };
        CHECK("tail: the longer side of a stereo sample counts", tailLength(st, 2, 60000, 32, 0) == 40001);
        V s(500, 1); const int16_t* q[1] = { s.data() };
        CHECK("tail: an all-quiet sample is left alone", tailLength(q, 1, 500, 32, 0) == 500);
        CHECK("tail: the fade ends at zero", fadeOutGain(99, 100, 20) == 0.0f && fadeOutGain(79, 100, 20) == 1.0f && fadeOutGain(10, 100, 0) == 1.0f);
    }
    { // TG-064
        V x = sine(100.3, 12000, 44100); LoopCrossfade f; const uint32_t a = 10000, n = 20000;
        uint32_t len = f.start(&x[a], n, a, 2000, false); V y(len); for (uint32_t i = 0; i < len; i++) y[i] = f.at(i);
        CHECK("loop: with sound in front, the length stays", len == n);
        CHECK("loop: untouched up to the crossfade", std::equal(y.begin(), y.end() - 2000, x.begin() + a));
        CHECK("loop: the end runs into the start", y[len - 1] == x[a - 1] && absolute(y[0] - y[len - 1]) < 200);
        len = f.start(x.data(), n, 0, 2000, true); y.resize(len); for (uint32_t i = 0; i < len; i++) y[i] = f.at(i);
        CHECK("loop: with nothing in front, it gets shorter by the crossfade", len == n - 2000);
        CHECK("loop: and still runs into the start", absolute(y[0] - x[len]) <= 1 && absolute(y[0] - y[len - 1]) < 250);
        CHECK("loop: a crossfade longer than half the loop is limited", f.start(x.data(), 100, 0, 5000, false) == 50 && f.start(&x[30], 1000, 30, 400, false) == 1000 && f.fade == 30);
        CHECK("loop: nothing breaks on tiny loops", f.start(x.data(), 1, 0, 50, false) == 1 && f.at(0) == x[0]);
    }
    { // TG-066
        V x = sine(220, 9000, 44100), c = x, y; const int at[5] = { 5000, 12000, 20011, 30000, 41000 };
        c[at[0]] += 9000; c[at[1]] -= 12000; c[at[1] + 1] -= 7000; for (int k = 0; k < 6; k++) c[at[2] + k] = 20000; c[at[3]] = -20000; for (int k = 0; k < 20; k++) c[at[4] + k] += (k % 2 ? -8000 : 8000);
        const int n = repairs(c, y, 60);
        CHECK("click: all five found, nothing else", n == 5);
        CHECK("click: repaired to within 2 % of the original", worst(x, y) < 700);
        CHECK("click: a clean tone is not touched", repairs(x, y, 100) == 0 && y == x);
        V d = drums(88200); 
        CHECK("click: drum hits are not touched at 60", repairs(d, y, 60) == 0);
        V e = d; e[5512 * 3 + 5000] += 12000; const int k = repairs(e, y, 60);
        CHECK("click: a click between the hits is", k == 1 && absolute(y[5512 * 3 + 5000] - d[5512 * 3 + 5000]) < 1200);
        V s = sine(60, 9000, 20000); for (int i = 10000; i < 20000; i++) s[i] = toPcm(9000 * sinf(6.2832f * 60 * i / 44100 + 2.0f));
        const int before = absolute(s[10000] - s[9999]); const int m = repairs(s, y, 80); int jump = 0; for (int i = 9950; i < 10050; i++) jump = std::max(jump, absolute(y[i] - y[i - 1]));
        printf("      a bad join: step %d, now %d (%d repaired)\n", before, jump, m);
        CHECK("click: a bad join is smoothed", jump < before / 1.5);
        V t(3, 100); CHECK("click: tiny samples", repairs(t, y, 100) == 0);
    }
    printf("sample tools: %d failed\n", failed);
    return failed != 0;
}
