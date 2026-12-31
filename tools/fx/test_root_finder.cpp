// Twisted (TG-043): the note of made-up basses, stabs, plucks and drones, and no note where there is none.
#include "../../core/effector/rootFinder.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
static double w() { return rand() / (double)RAND_MAX * 2 - 1; }
static std::vector<int16_t> make(int n, std::function<double(double, int)> f, double rate = 44100) { std::vector<int16_t> x(n); for (int i = 0; i < n; i++) x[i] = (int16_t)std::max(-32767., std::min(32767., 20000 * f(i / rate, i))); return x; }
static bool find(const std::vector<int16_t>& x, float& root, double rate = 44100) // as the instrument screen does
{
    static RootFinder f; f.start(rate); const int n = x.size(); if (n < RootFinder::kPiece) return false;
    for (int k = 0; k < RootFinder::kPlaces; k++) { const int at = (int64_t)(n - RootFinder::kPiece) * (k + 1) / (RootFinder::kPlaces + 2); std::copy_n(&x[at], RootFinder::kPiece, f.in); f.listen(RootFinder::kPiece); }
    return f.result(root);
}
int main()
{
    srand(3); const double tau = 6.283185307;
    struct { const char* name; std::function<double(double, double)> f; double low, high, most; } kinds[] = {
        { "sine sub", [=](double f, double t) { return .8 * sin(tau * f * t); }, 28, 40, 4 },
        { "saw", [](double f, double t) { return .7 * (2 * fmod(f * t, 1) - 1); }, 28, 88, 4 },
        { "square", [](double f, double t) { return fmod(f * t, 1) < .5 ? .6 : -.6; }, 28, 88, 4 },
        { "Reese, two saws 14 cents apart", [](double f, double t) { return .45 * (2 * fmod(f * t, 1) - 1) + .45 * (2 * fmod(f * 1.0081 * t, 1) - 1); }, 28, 52, 20 },
        { "pluck with noise", [=](double f, double t) { return exp(-3 * t) * (.6 * sin(tau * f * t) + .3 * sin(tau * 2 * f * t) + .2 * sin(tau * 3 * f * t) + .02 * w()); }, 36, 84, 4 },
        { "weak root, strong 2nd and 3rd", [=](double f, double t) { return .1 * sin(tau * f * t) + .5 * sin(tau * 2 * f * t) + .4 * sin(tau * 3 * f * t); }, 33, 70, 4 },
    };
    for (auto& k : kinds) { double worst = 0; int none = 0; for (int i = 0; i < 40; i++) { const double note = k.low + (k.high - k.low) * i / 39.0 + .013 * i, hz = 440 * pow(2, (note - 69) / 12); float r = 0; if (!find(make(50000, [&](double t, int) { return k.f(hz, t); }), r)) none++; else { const double mid = k.most > 10 ? note + .07 : note; worst = std::max(worst, 100 * fabs(r - mid)); } }
        printf("      %s: worst %.1f cents, %d of 40 not found\n", k.name, worst, none); CHECK("root: right", none == 0 && worst < k.most); }
    { float r; const double hz = 440 * pow(2, (45 - 69) / 12.); CHECK("root: half-rate import", find(make(30000, [&](double t, int) { return .7 * (2 * fmod(hz * t, 1) - 1); }, 22050), r, 22050) && fabs(r - 45) < .05); }
    { int wrong = 0; float r; for (int i = 0; i < 30; i++) wrong += find(make(50000, [](double, int) { return .5 * w(); }), r); CHECK("noise has no note", wrong == 0); CHECK("silence neither", !find(std::vector<int16_t>(50000), r)); CHECK("nor a scrap", !find(std::vector<int16_t>(3000, 9), r));
      wrong = 0; for (int i = 0; i < 20; i++) { std::vector<double> m(88200); for (int h = 0; h < 16; h++) for (int j = 0; j < 5000; j++) m[h * 5500 + j] += exp(-j / 1200.) * (h % 4 == 0 ? sin(tau * (55 * j / 44100. + 2 * (1 - exp(-j / 500.)))) : h % 4 == 2 ? .4 * sin(tau * 190 * j / 44100) + .6 * w() : .3 * w()); wrong += find(make(88200, [&](double, int j) { return .7 * m[j]; }), r); } CHECK("nor a break", wrong == 0); }
    { bool ok = true; for (int i = 0; i < 1200; i++) { const float root = 24 + i * .0731f; int s, c; RootFinder::toC(root, s, c); const float to = root + s + c * .01f; ok &= s >= -6 && s <= 6 && std::abs(c) <= 50 && fabsf(to / 12 - roundf(to / 12)) * 12 < .0051f; } CHECK("tuning: to the nearest C, within half a cent", ok); }
    printf("root finder: %zu bytes, %d failed\n", sizeof(RootFinder), failed); return failed != 0;
}
