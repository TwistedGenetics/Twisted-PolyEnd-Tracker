// Twisted: Break Lab's engine (TG-012, 013, 016, 017, 019, 021, 028, 044) on a computer: the same source as in the firmware.
// The breaks are made here, so that every hit's true position is known.
#include "../../core/effector/breakCore.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace breaklab;
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
typedef std::vector<int16_t> V;
static double rnd() { return rand() / (double)RAND_MAX * 2 - 1; }
struct Truth { uint32_t at; char type; };
struct Break { V x; std::vector<Truth> hits; };
// K kick, S snare, H hat, g ghost snare; one letter per 1/16 note
static Break make(const char* pattern, double bpm, int bars, double swing, double jitterMs, double room, int seed = 1)
{
    srand(seed); Break b; const double st = 44100 * 15 / bpm; const int n = (int)(st * 16 * bars + 0.5); std::vector<double> m(n + 30000);
    for (int i = 0; i < 16 * bars; i++) { const char c = pattern[i % 16]; if (c == '.') continue;
        double at = i * st + (i % 2 ? swing * st : 0) + (i ? jitterMs * 44.1 * rnd() : 0); const uint32_t p = (uint32_t)(at < 0 ? 0 : at);
        const double amp = c == 'K' ? 1 : c == 'S' ? .9 : c == 'H' ? .35 : .16; const double len = c == 'K' ? 5000 : c == 'S' ? 3500 : c == 'H' ? 900 : 1500;
        double lp = 0;
        for (int k = 0; k < (int)(len * 5) && p + k < m.size(); k++) { const double e = exp(-k / len) * std::min(1.0, k / 12.0), w = rnd(); lp += .3 * (w - lp);
            double v = c == 'K' ? sin(6.2832 * (55 * k / 44100. + 2.2 * (1 - exp(-k / 700.)))) + (k < 200 ? .25 * w : 0) : c == 'H' ? (w - lp) : .5 * sin(6.2832 * 190 * k / 44100) + .7 * w;
            m[p + k] += v * e * amp * 13000; }
        b.hits.push_back({ p, c }); }
    for (int i = 0; i < n; i++) b.x.push_back(sampletools::toPcm((float)(m[i] + room * 32768 * rnd())));
    return b;
}
struct Score { int found, missed, extra; double worstMs; };
static Score score(const Slices& s, const Break& b, const char* types)
{
    Score r = {}; std::vector<bool> used(s.count);
    for (const Truth& t : b.hits) { int best = -1; double d = 1e9; for (int i = 0; i < s.count; i++) { const double e = fabs((double)s.position[i] - t.at); if (e < d) { d = e; best = i; } }
        if (d < 44.1 * 12) { used[best] = true; r.found++; if (d / 44.1 > r.worstMs) r.worstMs = d / 44.1; } else if (strchr(types, t.type)) r.missed++; }
    for (int i = 0; i < s.count; i++) r.extra += !used[i];
    return r;
}
static void listen(HitFinder& f, const V& x) { f.start(x.data(), x.size()); while (!f.done()) f.step(37); }
static V render(const V& x, const Slices& s, int fade, int block) { Renderer r; r.start(x.data(), x.size(), s, fade); V y(x.size()); for (size_t i = 0; i < x.size(); i += block) r.process(&y[i], i, std::min<size_t>(block, x.size() - i)); return y; }
int main()
{
    HitFinder* f = new HitFinder; printf("      hit finder: %zu bytes, slices %zu bytes\n", sizeof(HitFinder), sizeof(Slices));
    struct { const char* name; const char* p; double bpm; int bars; double swing, jit, room; } set[] = {
        { "two-step 174", "K.H.S.HK.HK.S.H.", 174, 2, 0, 0, .0005 }, { "funk break 136, swung, loose", "K.K.S.HgHgKKHSH.", 136, 2, .08, 4, .002 },
        { "fast break 168 with ghosts", "K.KgS.Hg.gKgSgH.", 168, 2, .04, 3, .001 }, { "slow break 102, noisy", "K.HHSHHKHKHHSHHg", 102, 1, .1, 5, .004 } };
    for (auto& t : set) { // TG-012
        Break b = make(t.p, t.bpm, t.bars, t.swing, t.jit, t.room); listen(*f, b.x); Slices s; s = Slices(); sliceHits(s, *f, 50); const Score a = score(s, b, "KS"); s = Slices(); sliceHits(s, *f, 80); const Score c = score(s, b, "KSH");
        s = Slices(); sliceHits(s, *f, 20); const int few = s.count;
        printf("      %s: %zu hits; at 20: %d slices; at 50: %d right, %d kick/snare missed, %d extra; at 80: %d right, %d missed, %d extra, worst %.1f ms\n", t.name, b.hits.size(), few, a.found, a.missed, a.extra, c.found, c.missed, c.extra, c.worstMs);
        CHECK("hits: at 50 no kick or snare is missed, nothing invented", a.missed == 0 && a.extra <= 1);
        CHECK("hits: at 80 the hats too, within 6 ms", c.missed <= 1 && c.extra <= 1 && c.worstMs < 6);
        CHECK("hits: less sensitivity, fewer slices", few <= a.found + a.extra);
        const Tempo m = findTempo(*f, b.x.size(), 44100); printf("      tempo %.2f (true %.0f), confidence %d\n", m.bpm, t.bpm, m.confidence); // TG-044
        CHECK("tempo: right to 0.1 BPM", fabs(m.bpm - t.bpm) < .1);
        V longer = b.x; longer.insert(longer.end(), 9000, 0); listen(*f, longer); const Tempo l = findTempo(*f, longer.size(), 44100);
        printf("      with a silent tail: %.2f, confidence %d\n", l.bpm, l.confidence);
    }
    { V z(44100, 0); listen(*f, z); Slices s; sliceHits(s, *f, 100); CHECK("hits: silence gives one slice, no tempo", f->hits() == 0 && s.count == 1 && findTempo(*f, z.size(), 44100).bpm == 0);
      V n(88200); srand(5); for (auto& v : n) v = (int16_t)(rnd() * 9000); listen(*f, n); CHECK("tempo: steady noise gives none", findTempo(*f, n.size(), 44100).bpm == 0);
      V t(50, 100); listen(*f, t); s = Slices(); sliceHits(s, *f, 100); CHECK("hits: tiny sample", s.count == 1); }
    Break b = make(set[2].p, 168, 2, .04, 3, .001); listen(*f, b.x); const uint32_t L = b.x.size();
    for (int parts : { 4, 8, 16, 32 }) { Slices s; sliceGrid(s, *f, L, parts); bool ok = s.count == parts; for (int i = 0; i < s.count; i++) ok &= s.position[i] == (uint32_t)((uint64_t)L * i / parts); CHECK("grid: equal parts", ok); } // TG-013
    { Slices s; sliceGrid(s, *f, L, 64); bool ok = s.count > 16 && s.count <= 48; for (int i = 0; i < s.count; i++) { const double g = s.position[i] / (L / 64.0); ok &= fabs(g - round(g)) < .001; } CHECK("grid: 64 parts keeps the parts with a hit, on the grid", ok); }
    { // TG-016
        Slices s; sliceHits(s, *f, 60); s.position[3] += 777; const uint32_t p = s.position[3]; s.flags[3] |= Slices::kLocked | Slices::kReversed; s.gain[3] = -6; s.gain[4] = 5;
        for (int k = 0; k < 6; k++) { if (k % 2) sliceGrid(s, *f, L, 8 << (k / 2)); else sliceHits(s, *f, 30 * (k / 2 + 1)); int at = -1; for (int i = 0; i < s.count; i++) if (s.position[i] == p) at = i; bool sorted = true; for (int i = 1; i < s.count; i++) sorted &= s.position[i] > s.position[i - 1];
            CHECK("lock: a locked slice keeps its place, gain and direction", at >= 0 && s.locked(at) && s.reversed(at) && s.gain[at] == -6 && sorted); }
        Slices full; for (int i = 0; i < 60; i++) full.insert(i * 5000, 10); CHECK("slices: never more than 48", full.count == 48); for (int i = 0; i < 48; i++) full.flags[i] = 1; sliceHits(full, *f, 100); CHECK("lock: all 48 locked, nothing changes", full.count == 48 && full.position[47] == 47 * 5000); }
    { // TG-017, 019, 021
        Slices s; sliceHits(s, *f, 70); CHECK("render: nothing edited gives the original, sample for sample", !s.edited() && render(b.x, s, 88, 512) == b.x);
        s.flags[2] |= Slices::kReversed; V y = render(b.x, s, 0, 512); const uint32_t p2 = s.position[2], p3 = s.position[3]; bool rev = true; for (uint32_t i = p2; i < p3; i++) rev &= y[i] == b.x[p2 + p3 - 1 - i];
        CHECK("render: a slice reversed exactly, the rest untouched", rev && std::equal(y.begin(), y.begin() + p2, b.x.begin()) && std::equal(y.begin() + p3, y.end(), b.x.begin() + p3));
        V z = render(b.x, s, 88, 512); CHECK("render: with a crossfade the next hit's attack is untouched", std::equal(z.begin() + p3, z.end(), b.x.begin() + p3) && z != y && std::equal(z.begin(), z.begin() + p2 - 88, b.x.begin()));
        CHECK("render: block size does not matter", render(b.x, s, 88, 512) == render(b.x, s, 88, 8192) && z == render(b.x, s, 88, 1));
        Slices g; g.insert(0, 1); g.insert(20000, 1); g.insert(40000, 1); V tone(60000); for (int i = 0; i < 60000; i++) tone[i] = (int16_t)(8000 * sin(6.2832 * 100.7 * i / 44100)); g.gain[1] = -6; g.flags[1] = Slices::kReversed;
        auto jump = [](const V& v) { int j = 0; for (size_t i = 1; i < v.size(); i++) j = std::max(j, abs(v[i] - v[i - 1])); return j; }; const int hard = jump(render(tone, g, 0, 999)), soft = jump(render(tone, g, 88, 999)); printf("      largest step at the joins: %d without, %d with 2 ms\n", hard, soft);
        CHECK("render: the crossfade removes the clicks", hard > 1500 && soft < 300);
        V q = render(tone, g, 0, 999); CHECK("render: -6 dB is half", abs(q[30000] * 2 - (int)(1.0024 * tone[29999])) < 12); g.gain[1] = 12; V loud(60000, 30000); V c = render(loud, g, 0, 999); CHECK("render: too loud is limited, not wrapped", c[30000] == 32767);
        CHECK("render: length never changes", z.size() == b.x.size()); }
    { // TG-028
        const double st = 44100 * 15 / 168.0; bool ok = true; for (int i = 0; i < 64; i++) { Placed p = place((uint32_t)(i * st + 100), 100, 168, 44100, false); ok &= p.step == i && p.micro == 0; p = place((uint32_t)((i + .5) * st), 0, 168, 44100, false); ok &= p.step == i && p.micro == 50; p = place((uint32_t)((i + 1) * st) - 80, 0, 168, 44100, false); ok &= p.step == i + 1 && p.micro == 0; for (int k = 0; k < 480; k++) { const double at = i + k / 480.0; p = place((uint32_t)(at * st), 0, 168, 44100, false); ok &= fabs(p.step + p.micro / 100.0 - at) < .037 && p.micro < 100; } p = place((uint32_t)((i + .4) * st), 0, 168, 44100, true); ok &= p.step == i && p.micro == 0; } CHECK("pattern: steps and micro-steps", ok); }
    { bool near = true, inRange = true; for (int h = 0; h < 100; h++) { const int v = microMove(h), clocks = v < 0 ? 0 : 1 + (v + 1) * 47 / 100; near &= clocks == (h * 48 + 50) / 100; inRange &= v >= -1 && v <= 99; } CHECK("pattern: the micro-move gives the nearest clock", near && inRange); }
    { bool ok = true; srand(9); for (int i = 0; i < 100000; i++) { const uint32_t len = 1000 + rand() % 1900000, at = rand() % len; const uint32_t back = fromInstrument(toInstrument(at, len), len); ok &= back <= at && at - back <= len / 65535 + 1; } CHECK("instrument: a stored slice is never after its marker, and within a 65535th", ok); }
    { // a silent first slice gives its step to the hit; a full pattern; the 1/16 grid
        V q(44100 * 4, 0); for (int k = 0; k < 8; k++) for (int i = 0; i < 3000; i++) q[900 + k * 20000 + i] = (int16_t)(9000 - 3 * i); Slices s; s.insert(0, 1); for (int k = 0; k < 8; k++) s.insert(900 + k * 20000, 64);
        static Plan plan; const float bpm = 60 * 44100 / 40000.f; plan.make(s, q.data(), q.size(), bpm, 44100, true, 16); CHECK("plan: the hit wins from the silence before it", plan.slice[0] == 1 && plan.crowded == 1 && plan.placed == 8 && plan.beyond == 0);
        bool two = true; for (int k = 0; k < 8; k++) two &= plan.slice[2 * k] == k + 1 && plan.micro[2 * k] == 0; CHECK("plan: each hit on its step", two);
        plan.make(s, q.data(), q.size(), bpm, 44100, true, 5); CHECK("plan: what is past the pattern's end is counted", plan.placed == 3 && plan.beyond == 5);
        Slices full; for (int i = 0; i < 48; i++) full.insert(i * 3600, 64); plan.make(full, q.data(), q.size(), 170, 44100, false, 128); int n = 0; for (int i = 0; i < 128; i++) n += plan.slice[i] >= 0; CHECK("plan: 48 slices all counted", n == plan.placed && plan.placed + plan.beyond + plan.crowded >= 48); }
    { // TG-026: made-up breaks with a known groove, any tempo, some hits left out, one hit far from the grid
        bool near = true, straight = true, filled = true; int worst = 0;
        for (int trial = 0; trial < 40; trial++)
        {
            srand(trial); const double bpm = 90 + rand() % 100, st = 44100 * 15 / bpm; int want[16]; for (int k = 0; k < 16; k++) want[k] = trial == 0 ? 0 : k % 2 ? 8 + (trial % 5) * 6 : (k % 4 == 2 ? trial % 7 : 0);
            V x((size_t)(st * 64) + 9000, 0); for (int k = 0; k < 64; k++) { if (k % 16 == 5 && trial % 2) continue; const size_t at = 500 + (size_t)((k + want[k % 16] / 100.0) * st); for (int i = 0; i < 2200; i++) x[at + i] += (int16_t)((rand() % 24000 - 12000) * exp(-i / 420.0)); }
            auto* h = new HitFinder; h->start(x.data(), x.size()); while (!h->done()) h->step(4096); Groove g{}; const bool ok = g.make(*h, 70, (float)bpm, 44100); near &= ok;
            for (int k = 0; k < 16; k++) { const int d = abs((int)g.late[k] - want[k]); if (g.heard >> k & 1) { worst = std::max(worst, d); near &= d <= 5; } else filled &= trial % 2 && k == 5 && g.late[k] > 0; } if (trial == 0) straight = g.most() <= 3;
            delete h;
        }
        printf("      groove: at most %d %% of a step off\n", worst); CHECK("groove: 40 made-up breaks, 90 to 189 BPM, within 5 % of a step", near); CHECK("groove: a straight break gives a straight groove", straight); CHECK("groove: a 1/16 without a hit follows its neighbours", filled);
        Groove g{}; g.late[1] = 50; CHECK("groove: amount", g.micro(17, 100) == microMove(50) && g.micro(1, 50) == microMove(25) && g.micro(1, 0) == -1 && g.micro(0, 100) == -1); HitFinder* e = new HitFinder; V quiet(44100, 0); e->start(quiet.data(), quiet.size()); while (!e->done()) e->step(4096); CHECK("groove: silence has none", !g.make(*e, 100, 170, 44100) && !g.make(*e, 100, 0, 44100)); delete e; }
    printf("break core: %d failed\n", failed); delete f; return failed != 0;
}
