// Twisted (TG-155): Break Lab's work on single hits (core/effector/sliceShape.h), on a computer.
#include "../../core/effector/sliceShape.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace breaklab;
static int failed = 0;
#define CHECK(w, c) do { const bool ok_ = (c); if (!ok_) failed++; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", w); } while (0)
using V = std::vector<int16_t>;
static double window[ShapedBreak::kWindow];
struct Out { V x[2]; uint32_t at[48]; bool ok; };
static Out make(const V& l, const V& r, const Slices& s, int only = -1, bool keep = false, int step = 1000, float bpm = 160, int cycle = 800, uint32_t limit = 2000000, uint32_t fade = 88, double* w = window)
{
    Out o; o.x[0].assign(limit, 77); o.x[1].assign(limit, 77);
    int16_t* to[2] = { o.x[0].data(), o.x[1].data() };
    static ShapedBreak b;
    o.ok = b.start({ { l.data(), r.data() }, 2, (uint32_t)l.size(), bpm, 44100, fade, cycle, keep }, s, only, to, limit, w);
    if (!o.ok) return o;
    for (int guard = 0; !b.done(); guard++) { b.step(step); if (guard > 50000000) abort(); }
    bool past = false; for (uint32_t i = b.length(); i < limit; i++) past |= o.x[0][i] != 77 || o.x[1][i] != 77;
    if (past) { printf("FAIL  wrote past the end\n"); failed++; }
    for (int c = 0; c < 2; c++) o.x[c].resize(b.length());
    for (int i = 0; i < s.count; i++) o.at[i] = b.position(i);
    return o;
}
static V hit(int n, double hz, double tau, unsigned seed) { srand(seed); V v(n); for (int i = 0; i < n; i++) v[i] = (int16_t)(20000 * exp(-i / tau) * (0.7 * sin(i * hz * 6.2831853 / 44100) + 0.3 * (rand() / (double)RAND_MAX * 2 - 1))); return v; }
static double rms(const V& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; i++) s += (double)v[i] * v[i]; return sqrt(s / (b - a)); }
static double tone(const V& v, size_t a, size_t n, double hz) { double re = 0, im = 0; for (size_t i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(6.2831853 * i / n); re += w * v[a + i] * cos(i * hz * 6.2831853 / 44100); im += w * v[a + i] * sin(i * hz * 6.2831853 / 44100); } return 4 * sqrt(re * re + im * im) / n; }
int main()
{
    const int step = 4134; // 1/16 at 160 BPM
    V l, r; for (int i = 0; i < 8; i++) { V h = hit(2 * step, 100 + 90 * i, 1500, i + 1), g = hit(2 * step, 100 + 90 * i, 1500, i + 50); l.insert(l.end(), h.begin(), h.end()); r.insert(r.end(), g.begin(), g.end()); }
    const V l0 = l, r0 = r;
    Slices s; for (int i = 0; i < 8; i++) s.insert(300 + i * 2 * step, 64);
    { // nothing done: what Renderer makes, sample for sample, with gain, reverse and crossfades
        s.gain[2] = -7; s.flags[4] = Slices::kReversed;
        bool same = true; for (uint32_t fade : { 0u, 88u, 880u }) for (int k = 0; k < 2; k++) { Renderer x; V want(l.size()); x.start(k ? r.data() : l.data(), l.size(), s, fade); x.process(want.data(), 0, l.size()); for (int st : { 1, 777, 100000 }) same &= make(l, r, s, -1, k, st, 160, 800, 2000000, fade).x[k] == want; }
        CHECK("nothing done to a hit: the break as before, sample for sample", same);
        s.gain[2] = 0; s.flags[4] = 0;
    }
    { // the stretch is the released Akaizer's
        s.shape[3].stretch = 180; const auto o = make(l, r, s, 3, false, 1000, 160, 800, 2000000, 0);
        akaizer::Core c; akaizer::Settings t; t.stretchPercent = 180; bool same = true;
        for (int k = 0; k < 2; k++) { const int16_t* in = (k ? r : l).data() + s.position[3]; const uint32_t n = c.setup(&in, 1, 2 * step, 44100, t); V want(n, 0); int16_t* w = want.data(); c.setOutput(&w); while (!c.isDone()) c.step(8192); same &= want == o.x[k]; }
        CHECK("stretch: the released Akaizer, sample for sample, on each channel", same && o.x[0].size() == (size_t)akaizer::roundHalfEven(2 * step * 1.8));
        CHECK("with or without the table of the grain", make(l, r, s, 3, false, 500, 160, 800, 2000000, 0, nullptr).x[0] == o.x[0]);
        const auto all = make(l, r, s); bool rest = true;
        const uint32_t longer = o.x[0].size() - 2 * step; for (int i = 0; i < 8; i++) { rest &= all.at[i] == s.position[i] + (i > 3 ? longer : 0); if (i != 2 && i != 3) for (int k = 0; k < 2 * step - 200 - (i == 7 ? 300 : 0); k++) rest &= all.x[0][all.at[i] + k] == l[s.position[i] + k]; }
        CHECK("the break grows by it, every other hit is the original and starts exactly", rest && all.x[0].size() == l.size() + longer);
        const auto kept = make(l, r, s, -1, true); rest = kept.x[0].size() == l.size(); for (int i = 0; i < 8; i++) rest &= kept.at[i] == s.position[i];
        CHECK("Keep Time: the break stays as long, every hit in its place", rest);
        s.shape[3].stretch = 50; const auto gap = make(l, r, s, -1, true); rest = gap.x[0].size() == l.size(); for (uint32_t i = s.position[3] + step + 2; i < s.position[4]; i++) rest &= gap.x[0][i] == 0; CHECK("Keep Time: a shorter hit leaves silence", rest);
        s.shape[3] = Shape();
    }
    { // TWP-085: each side by itself, at every setting; a sample at half the rate gets grains as long in time
        const V none(l.size(), 0); bool stays = true; for (int st = 105; st <= 400; st += 5) { s.shape[3].stretch = st; const auto o = make(l, none, s, 3); for (int16_t v : o.x[1]) stays &= v == 0; }
        CHECK("what is only on the left stays on the left, 105 to 400 %", stays); s.shape[3] = Shape();
        const V flat(40000, 9000); Slices one; one.insert(0, 1); one.shape[0].stretch = 200; auto count = [&](int tune, uint32_t n, float rate) { V o(3 * n, 0); int16_t* to[2] = { o.data(), o.data() }; ShapedBreak b; b.start({ { flat.data(), flat.data() }, 1, n, 160, rate, 0, 800, false, tune }, one, 0, to, o.size(), window); while (!b.done()) b.step(4000); const auto [lo, hi] = std::minmax_element(o.begin() + n / 4, o.begin() + 2 * n - n / 4); const int mid = (*lo + *hi) / 2; int c = 0; for (uint32_t i = n / 4; i < 2 * n - n / 4; i++) c += o[i] < mid && o[i + 1] >= mid; return c; };
        const int full = count(0, 40000, 44118), half = count(-12, 20000, 22059); printf("      grains: %d at the full rate, %d at half\n", full, half); CHECK("half-rate imports: as many grains in the same time", std::abs(full - half) <= 1 && full > 40);
    }
    { // musical lengths
        bool right = true; for (int k = 1; k < kNoteLengthCount; k++) for (float bpm : { 90.f, 160.f, 174.5f }) { s.shape[1] = Shape(); s.shape[1].length = k; const double want = kNoteLengths[k].steps * 15 * 44100 / bpm; const double clamped = std::fmin(std::fmax(want, 2 * step * .25), 2 * step * 20.); right &= fabs(make(l, r, s, 1, false, 5000, bpm).x[0].size() - clamped) <= 1; }
        CHECK("Length: every note value, to the sample, at three tempos", right);
        s.shape[1].length = 6; CHECK("no tempo: the hit stays as it is", make(l, r, s, 1, false, 5000, 0).x[0].size() == (size_t)2 * step); s.shape[1] = Shape();
    }
    { // pitch
        V t(44100); for (int i = 0; i < 44100; i++) t[i] = (int16_t)(12000 * sin(i * 440 * 6.2831853 / 44100)); Slices one; one.insert(0, 1);
        one.shape[0].pitch = 12; auto o = make(t, t, one, 0); CHECK("Pitch +12: 880 Hz and half as long, like a sampler", o.x[0].size() == 22050 && tone(o.x[0], 2000, 16384, 880) > 11500 && tone(o.x[0], 2000, 16384, 440) < 60);
        one.shape[0].length = 0; one.shape[0].stretch = 200; o = make(t, t, one, 0); CHECK("Pitch +12 with Stretch 200 %: 880 Hz and twice as long", o.x[0].size() == 88200 && tone(o.x[0], 20000, 32768, 880) > 2 * tone(o.x[0], 20000, 32768, 440));
        one.shape[0] = Shape(); one.shape[0].pitch = -24; o = make(t, t, one, 0); CHECK("Pitch -24", o.x[0].size() == 176400 && tone(o.x[0], 20000, 65536, 110) > 11500);
        // filter: tones either side
        V two(44100); for (int i = 0; i < 44100; i++) two[i] = (int16_t)(7000 * sin(i * 100 * 6.2831853 / 44100) + 7000 * sin(i * 6000 * 6.2831853 / 44100));
        one.shape[0] = Shape(); one.shape[0].filter = -60; o = make(two, two, one, 0); CHECK("Filter -60: the top goes, the bass stays", tone(o.x[0], 8000, 16384, 6000) < 200 && tone(o.x[0], 8000, 16384, 100) > 6300);
        one.shape[0].filter = 70; o = make(two, two, one, 0); CHECK("Filter +70: the bass goes, the top stays", tone(o.x[0], 8000, 16384, 100) < 200 && tone(o.x[0], 8000, 16384, 6000) > 6000);
        one.shape[0] = Shape(); one.shape[0].bits = 6; o = make(t, t, one, 0, false, 999, 160, 800, 2000000, 0); bool grid = true; for (int16_t v : o.x[0]) grid &= v % 1024 == 0; CHECK("Bits 6: on a grid of 1,024", grid && rms(o.x[0], 0, 44100) > 8000);
        one.shape[0] = Shape(); one.shape[0].attack = 50; one.shape[0].decay = 60; o = make(t, t, one, 0); CHECK("Attack and Decay", rms(o.x[0], 0, 400) < 1200 && rms(o.x[0], 2300, 4000) > 5500 && rms(o.x[0], 40000, 43000) < 0.02 * rms(o.x[0], 2300, 4000) * 2 && o.x[0].back() == 0);
        one.shape[0] = Shape(); one.shape[0].stretch = 200; one.flags[0] = Slices::kReversed; const V h = hit(20000, 200, 2000, 9); o = make(h, h, one, 0); CHECK("Reverse with Stretch: it swells", rms(o.x[0], 0, 8000) < 0.1 * rms(o.x[0], 32000, 39000));
        one.flags[0] = 0; CHECK("too long is refused, and nothing is written", !make(t, t, one, -1, false, 999, 160, 800, 88199).ok && make(t, t, one, -1, false, 999, 160, 800, 88200).ok);
    }
    { // anything at all, in steps of any size: the same result, no sample out of place, the original never written
        bool ok = true; srand(5);
        for (int k = 0; k < 150; k++) { const int n = 200 + rand() % 30000; V a(n), b(n); for (int i = 0; i < n; i++) { a[i] = rand(); b[i] = rand(); } Slices q; for (int i = rand() % 48; i > 0; i--) q.insert(rand() % n, 1 + rand() % 64);
            for (int i = 0; i < q.count; i++) { q.gain[i] = rand() % 37 - 24; q.flags[i] = rand() % 4; if (rand() % 3) { Shape& h = q.shape[i]; h.stretch = rand() % 2 ? 100 : 25 + rand() % (rand() % 5 ? 300 : 1976); h.length = rand() % 3 ? 0 : rand() % 15; h.pitch = rand() % 2 ? 0 : rand() % 49 - 24; h.filter = rand() % 2 ? 0 : rand() % 201 - 100; h.bits = 4 + rand() % 13; h.attack = rand() % 101; h.decay = rand() % 101; ok &= h.valid(); } }
            const bool keep = rand() % 2; const int cycle = 20 + rand() % 1981; const V a0 = a, b0 = b; const uint32_t fade = rand() % 881;
            const auto one = make(a, b, q, -1, keep, 1 + rand() % 20000, 60 + rand() % 140, cycle, 3000000, fade); (void)one; srand(k * 7); const auto x = make(a, b, q, -1, keep, 1 + rand() % 300, 160, cycle, 3000000, fade), y = make(a, b, q, -1, keep, 1000000, 160, cycle, 3000000, fade);
            ok &= x.ok == y.ok && x.x[0] == y.x[0] && x.x[1] == y.x[1] && a == a0 && b == b0; if (x.ok) for (int i = 1; i < q.count; i++) ok &= x.at[i] > x.at[i - 1]; srand(k + 100); }
        CHECK("150 random breaks: the same in small steps and large, hits in order, the original never written", ok && l == l0 && r == r0);
    }
    printf("slice shape: %d failed\n", failed); return failed != 0;
}
