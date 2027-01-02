// Twisted (TG-120): the source that runs on the Tracker, with takes that are made here.
#include "../../core/effector/autoSample.cpp"
#include <cstdio>
#include <vector>
using namespace auto_sample;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static uint32_t seed = 1; static float noise() { seed = seed * 1664525u + 1013904223u; return float(int(seed >> 8 & 0xFFFF) - 32768) / 32768.0f; }
struct Take { std::vector<int16_t> l, r; Audio a() { return { l.data(), r.data(), (uint32_t)l.size() }; } };
// quiet, a note with an attack, held, released; hum all the time
static Take make(float hz, float hum, float level, int quiet, int late, int hold, int release, int kind)
{
    Take t; const int n = quiet + late + hold + release * 6; double ph = 0, ph2 = 0;
    for (int i = 0; i < n; i++) { const int k = i - quiet - late; float e = k < 0 ? 0 : std::min(1.0f, k / 200.0f); if (k > hold) e *= std::exp(-float(k - hold) / release); ph += hz / kRate; ph2 += hz * 1.003 / kRate; const float s = kind == 0 ? std::sin(6.2831853 * ph) : float(ph - std::floor(ph)) * 2 - 1, s2 = kind == 0 ? s : float(ph2 - std::floor(ph2)) * 2 - 1;
        const float v = kind == 3 ? noise() : kind == 2 ? (s + s2) / 2 : s; t.l.push_back(int16_t(v * e * level + noise() * hum)); t.r.push_back(int16_t(v * e * level * 0.7f + noise() * hum)); }
    return t;
}
int main()
{
    { Plan p; CHECK(p.takes() == 9 && p.note(0) == 36 && p.note(8) == 84 && p.velocity(3) == 127); p.layers = 3; p.every = 12; CHECK(p.takes() == 15 && p.note(0) == 36 && p.note(3) == 48 && p.velocity(0) == 42 && p.velocity(1) == 84 && p.velocity(2) == 127); p.loop = 0; p.hold = 10; p.tail = 30; p.stereo = 0; CHECK(p.bytesEach() == 4u * 88200u && p.bytes() == 15u * 352800u); p.every = 1; p.layers = 1; p.low = 60; p.high = 71; CHECK(p.takes() == 12 && p.note(11) == 71); }
    int takes = 0;
    for (float hum : { 0.0f, 10.0f, 120.0f }) for (float level : { 900.0f, 9000.0f, 30000.0f }) for (int late : { 0, 90, 700, 3000 }) for (int kind = 0; kind < 4; kind++)
    {
        Take t = make(110.0f * (1 + takes % 7), hum, level, 6615, late, 30000, 3000, kind); const Cut c = trim(t.a(), 6615); CHECK(c.heard); const int start = 6615 + late; const int slack = int(200 * std::max(64.0f, hum * 2.2f) / level) + 260;
        CHECK((int)c.from >= start - 230 && (int)c.from <= start + slack); CHECK(c.to > uint32_t(start + 30000) && c.to <= t.l.size() && c.loudest > level * 0.5f); CHECK(isOver(t.a(), humOf(t.a(), 6615)) || hum < level * 0.2f); takes++;
    }
    { Take t = make(220, 50, 0, 6615, 0, 20000, 1000, 0); CHECK(!trim(t.a(), 6615).heard && isOver(t.a(), humOf(t.a(), 6615))); Take u = make(220, 5, 9000, 6615, 0, 60000, 10, 0); u.l.resize(40000); u.r.resize(40000); CHECK(!isOver(u.a(), humOf(u.a(), 6615))); }
    // Loops: played round, the seam is no louder than the sound itself; what comes before the blend is not touched
    float worst = 0; int found = 0;
    for (int kind = 0; kind < 4; kind++) for (float hz : { 33.0f, 61.7f, 110.0f, 261.6f, 523.3f, 1046.5f, 1975.5f }) for (int hold : { 30000, 88200, 220500 })
    {
        Take t = make(hz, 2, 20000, 100, 0, hold, 400, kind); t.l.resize(hold + 100); t.r.resize(hold + 100); Take was = t; const Audio a = t.a(); const Loop loop = makeLoop(a, hold / 4, a.length - 200); CHECK(loop.found); found++; const uint32_t s = place(loop.from, a.length), e = place(loop.to, a.length); CHECK(s < e && e + 128 <= a.length && e - s >= 5000);
        for (uint32_t i = 0; i < e - kRate / 20 - 130; i++) CHECK(t.l[i] == was.l[i] && t.r[i] == was.r[i]);
        for (int i = -127; i < 127; i++) CHECK(std::abs(t.l[s + i] - t.l[e + i]) <= 1 && std::abs(t.r[s + i] - t.r[e + i]) <= 1); // moved to a zero: both by the same
        if (kind != 3) { int step = 0, seam = 0; for (uint32_t i = s + 1; i < e - 4000; i++) step = std::max(step, std::abs(was.l[i] - was.l[i - 1])); seam = std::abs(t.l[s] - t.l[e - 1]); CHECK(seam <= step + 40); for (uint32_t i = e - 3000; i < e; i++) CHECK(std::abs(t.l[i] - t.l[i - 1]) <= step * (kind == 2 ? 2.3f : 1.3f) + 60); }
        // the level through the blend
        const auto power = [&](const std::vector<int16_t>& x, uint32_t at) { double p = 0; for (int i = 0; i < 2048; i++) p += double(x[at + i]) * x[at + i]; return std::sqrt(p / 2048); }; const double in = power(t.l, e - 2300), before = power(was.l, e - 2300); worst = std::max(worst, float(std::fabs(20 * std::log10(in / before)))); if (kind < 2) CHECK(loop.differs < 0.02f);
    }
    CHECK(worst < 4.0f); { Take t = make(100, 0, 9000, 10, 0, 3000, 10, 0); CHECK(!makeLoop(t.a(), 0, 3000).found); } // too short: none
    { Take t = make(100, 0, 9000, 0, 0, 20000, 100, 0); fadeOut(t.a(), 500); CHECK(t.l.back() == 0); }
    printf("auto sampling: all passed, %d takes, %d loops, level through the blend within %.1f dB\n", takes, found, worst);
}
