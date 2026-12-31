// Twisted (TG-014, 030): which drum it is, over many made-up drums, and the patterns played with them.
#include "../../core/effector/breakDrums.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
using namespace breaklab;
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
static double u(double a, double b) { return a + (b - a) * rand() / RAND_MAX; }
static std::vector<double> drum(char c)
{
    std::vector<double> y(9000); const double amp = u(.15, .9); double lp = 0, hp = 0;
    const double f = c == 'K' ? u(42, 75) : u(165, 260), sweep = u(.8, 3), fall = u(300, 900), len = c == 'K' ? u(2500, 7000) : c == 'S' ? u(1500, 4500) : u(300, 3500), noise = c == 'K' ? u(0, .15) : u(.35, .9), tone = u(.25, .7), dull = c == 'S' ? u(.3, .9) : u(.45, .8);
    for (size_t i = 0; i < y.size(); i++) { const double w = u(-1, 1), e = std::min(1.0, i / 10.0) * exp(-(double)i / len); lp += dull * (w - lp); hp += .35 * (w - hp);
        y[i] = amp * e * (c == 'K' ? sin(6.2832 * (f * i / 44100 + sweep * (1 - exp(-(double)i / fall)))) + (i < 300 ? noise * w : 0) : c == 'S' ? tone * sin(6.2832 * f * i / 44100) * exp(-(double)i / 2500) + noise * lp : (w - hp)); }
    return y;
}
int main()
{
    srand(11); const char* names = "KSH"; const Drum want[3] = { Drum::kick, Drum::snare, Drum::hat };
    for (int layer = 0; layer < 2; layer++) for (double rate : { 44100., 22050. }) { int wrong[3] = {}; const int each = 400;
        for (int k = 0; k < 3; k++) for (int n = 0; n < each; n++) { auto y = drum(names[k]); if (layer && k < 2) { auto h = drum('H'); double a = 0, b = 0; for (size_t i = 0; i < 2600; i++) { a += y[i] * y[i]; b += h[i] * h[i]; } const double g = .5 * sqrt(a / b); for (size_t i = 0; i < y.size(); i++) y[i] += h[i] * g; }
            std::vector<int16_t> x; for (size_t i = 0; i < y.size(); i += rate < 30000 ? 2 : 1) x.push_back((int16_t)std::max(-32767., std::min(32767., 32767 * (rate < 30000 && i + 1 < y.size() ? (y[i] + y[i + 1]) / 2 : y[i])))); wrong[k] += listenToDrum(x.data(), x.size(), (float)rate).kind != want[k]; }
        printf("      %s, %.0f Hz: wrong of %d: %d kicks, %d snares, %d hats\n", layer ? "a hat over kicks and snares" : "single drums", rate, each, wrong[0], wrong[1], wrong[2]); CHECK("drums: at least 19 of 20 are heard right", std::max(wrong[0], std::max(wrong[1], wrong[2])) <= each / 20); }
    std::vector<int16_t> none(5000); CHECK("drums: silence is no drum, a scrap neither", listenToDrum(none.data(), 5000, 44100).kind == Drum::other && listenToDrum(none.data(), 0, 44100).kind == Drum::other && listenToDrum(none.data(), 100, 44100).kind == Drum::other);
    bool form = true; std::set<std::string> all; for (auto& t : kTemplates) { form &= strlen(t.steps) == 32 && strspn(t.steps, "KSHg.") == 32 && t.steps[0] == 'K' && strlen(t.name) < 12; all.insert(t.steps); } CHECK("beats: two bars each, begin with a kick, all different", form && all.size() == kTemplateCount);
    bool ok = true, quiet = true, varied = true; for (int n = 0; n < 500; n++) { DrumSound d[kMaxSlices]; const int slices = 1 + rand() % 48; for (int i = 0; i < slices; i++) d[i] = { (Drum)(rand() % 4), (float)u(.01, .5) }; Kit k; k.make(d, slices); float top = 0; for (int i = 0; i < slices; i++) if (d[i].kind == Drum::snare) top = std::max(top, d[i].level);
        for (int w = 0; w < kTemplateCount; w++) for (uint32_t take = 0; take < 4; take++) for (int s = 0; s < 130; s++) { const char c = kTemplates[w].steps[s % 32]; const TemplateNote a = templateNote(k, w, s, take); if (c == '.') { ok &= a.slice < 0; continue; } const int have = c == 'K' ? k.count[0] : c == 'H' ? k.count[2] : c == 'S' ? k.count[1] : k.count[1] + k.count[3]; ok &= (a.slice >= 0) == (have > 0) && a.slice < slices; if (a.slice < 0) continue; const DrumSound& x = d[a.slice]; ok &= x.kind == (c == 'K' ? Drum::kick : c == 'H' ? Drum::hat : Drum::snare); if (c == 'S') quiet &= x.level > .5f * top && a.volume < 0; if (c == 'g') quiet &= k.count[3] ? x.level <= .5f * top && a.volume < 0 : a.volume == 30; } }
    CHECK("beats: every step gets its drum, or nothing when the break has none", ok); CHECK("beats: loud snares on the beat, ghosts are quiet ones", quiet);
    { DrumSound d[8]; for (int i = 0; i < 8; i++) d[i] = { i < 4 ? Drum::kick : Drum::snare, .5f }; Kit k; k.make(d, 8); int used[8] = {}; for (uint32_t t = 1; t < 200; t++) for (int s = 0; s < 32; s++) { const auto a = templateNote(k, 1, s, t); if (a.slice >= 0) used[a.slice]++; } int lo = 1 << 30, hi = 0; for (int i = 0; i < 4; i++) { lo = std::min(lo, used[i]); hi = std::max(hi, used[i]); } varied &= lo > hi * 3 / 4; CHECK("beats: over many takes every slice has its turn", varied); }
    printf("break drums: %d failed\n", failed); return failed != 0;
}
