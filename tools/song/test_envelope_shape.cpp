// Twisted (TG-115): the envelope picture. Names as all the synths have them, and the shape for every setting
#include "EnvelopeShape.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
using namespace twisted_envelope;
int main()
{
    size_t b = 99; CHECK(knobOf("Attack", b) == kAttack && b == 0); CHECK(knobOf("ATTACK", b) == kAttack && b == 0); CHECK(knobOf("Filter Sustain", b) == kSustain && b == 7); CHECK(knobOf("Amp Env Sustain", b) == kSustain && b == 8);
    CHECK(knobOf("Decay/Release", b) == kDecay && b == 0); CHECK(knobOf("DECAY", b) == kDecay); for (const char* n : { "", "Cutoff", "Sus4", "Decay Shape", "Env Decay / Rel2", "XAttack", "Attack Time" }) CHECK(knobOf(n, b) == kNone);
    long n = 0;
    for (int there = 1; there < 16; there++) for (int a = 0; a <= 4; a++) for (int d = 0; d <= 4; d++) for (int s = 0; s <= 4; s++) for (int r = 0; r <= 4; r++)
    {
        Shape e; const int v[4] = { a, d, s, r }; for (int k = 0; k < 4; k++) { e.there[k] = there >> k & 1; e.knob[k] = e.there[k] ? v[k] / 4.0f : 0; }
        int8_t p[64]; e.points(p, 64); int top = 0; for (int i = 0; i < 64; i++) { CHECK(p[i] >= 0); if (p[i] > p[top]) top = i; } CHECK(p[top] >= 110 && p[63] == 0); // it always reaches the top, and ends at nothing
        for (int i = 1; i < 64; i++) CHECK(i <= top ? p[i] >= p[i - 1] : p[i] <= p[i - 1]); // up once, then only down
        if (e.there[2] && e.there[1]) CHECK(abs(p[42] - int(std::lround(127 * e.knob[2]))) <= 1); // the level of Sustain
        int last = -1; for (Knob k : { kAttack, kDecay, kSustain, kRelease }) { const int m = e.middle(k); CHECK(m >= last && m <= 127); last = m; } n++;
    }
    printf("envelope shapes: %ld passed\n", n);
}
