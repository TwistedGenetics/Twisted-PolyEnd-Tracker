// Twisted (TG-088): the packed Undo and Redo against a model that keeps whole patterns without limit
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <vector>
#include "PatternHistory.h"
struct Step { int8_t note; uint8_t instrument; struct { uint8_t type, value; } fx[2]; int8_t volume, micromove; };
struct Pattern { uint8_t header[28]; struct Track { uint8_t length; Step step[128]; } track[16]; uint32_t crc; }; // as Sequencer::strPattern: 16,432 bytes
static_assert(sizeof(Pattern) == 16432);
struct Note { uint8_t pattern; int16_t step; };
using History = PatternHistory<Pattern, Note, 19 * sizeof(Pattern)>;
static History h; static int failed = 0;
#define CHECK(ok, ...) do { if (!(ok)) { if (failed++ < 10) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)
static int r(int n) { return rand() % n; }
static bool same(const Pattern& a, const Pattern& b) { return !memcmp(&a, &b, sizeof a); }
static void empty(Pattern& p) { memset(&p, 0, sizeof p); for (auto& t : p.track) { t.length = 63; for (auto& s : t.step) s = { -1, 0, { { 0, 0 }, { 0, 0 } }, -1, -1 }; } }
static void edit(Pattern& p, int how)
{
    if (how == 0) { Step& s = p.track[r(16)].step[r(128)]; s.note = int8_t(r(120)); s.instrument = uint8_t(r(48)); }
    else if (how == 1) { auto& t = p.track[r(16)]; for (int i = r(4); i < 128; i += 1 + r(4)) t.step[i] = { int8_t(r(120)), uint8_t(r(48)), { { uint8_t(r(40)), uint8_t(r(256)) }, { 0, 0 } }, int8_t(r(100)), int8_t(r(50)) }; }
    else if (how == 2) { for (size_t i = 0; i < sizeof p; i++) ((uint8_t*)&p)[i] = uint8_t(rand()); } // the worst: no two steps alike
    else if (how == 3) empty(p);
    else { p.track[r(16)].length = uint8_t(r(128)); p.crc = uint32_t(rand()); p.header[r(28)] ^= 1; }
}
int main()
{
    int least = 1000;
    for (int kind = 0; kind < 3; kind++) // mostly small changes, music, noise
        for (int run = 0; run < 12; run++)
        {
            srand(kind * 100 + run); h.clear(); Pattern now; Note nowNote{ 0, 0 }; empty(now); std::vector<std::pair<Pattern, Note>> undo, redo; static Pattern then; Note note{};
            for (int k = 0; k < 4000; k++)
            {
                const int what = r(100);
                if (what < 55)
                {
                    h.store(now, nowNote); undo.push_back({ now, nowNote }); redo.clear(); edit(now, kind == 2 ? 2 : kind == 1 ? (r(30) ? 1 : 4) : r(20) ? 0 : r(5)); if (r(10) == 0) nowNote = { uint8_t(r(255)), int16_t(r(128)) };
                }
                else if (what < 80)
                {
                    const bool did = h.undo(now, nowNote, then, note); if (!did) { CHECK(h.undoCount() == 0, "no undo with %d", h.undoCount()); undo.clear(); continue; }
                    CHECK(!undo.empty() && same(then, undo.back().first) && note.pattern == undo.back().second.pattern && note.step == undo.back().second.step, "undo %d", k); if (undo.empty()) break; redo.push_back({ now, nowNote }); now = undo.back().first; nowNote = undo.back().second; undo.pop_back();
                }
                else if (what < 95)
                {
                    const bool did = h.redo(now, nowNote, then, note); if (!did) { CHECK(h.redoCount() == 0, "no redo"); redo.clear(); continue; }
                    CHECK(!redo.empty() && same(then, redo.back().first), "redo %d", k); if (redo.empty()) break; undo.push_back({ now, nowNote }); now = redo.back().first; nowNote = redo.back().second; redo.pop_back();
                }
                else if (!undo.empty() && h.undoCount() > 0) { CHECK(h.last(then) && same(then, undo.back().first), "last"); if (r(2)) { h.drop(); undo.pop_back(); } }
                CHECK(h.undoCount() <= (int)undo.size() && h.redoCount() <= (int)redo.size(), "more than there was");
                if (undo.size() >= 400 && h.undoCount() + h.redoCount() > 0) least = std::min(least, kind == 2 ? 1000 : h.undoCount());
            }
        }
    // how many steps there are: a busy 64 step pattern on 8 tracks, one note changed each time; and the worst case
    srand(1); Pattern p; empty(p); for (int t = 0; t < 8; t++) for (int s = 0; s < 64; s += 1 + r(3)) p.track[t].step[s] = { int8_t(r(120)), uint8_t(t), { { 0, 0 }, { uint8_t(r(9)), uint8_t(r(99)) } }, -1, -1 };
    h.clear(); int most = 0; for (int i = 0; i < 1000; i++) { h.store(p, { 1, 1 }); edit(p, 0); most = std::max(most, h.undoCount()); } const int music = h.undoCount();
    h.clear(); for (int i = 0; i < 100; i++) { edit(p, 2); h.store(p, { 1, 1 }); } const int worst = h.undoCount();
    CHECK(music >= 60 && most >= 120 && worst >= 13, "%d and %d", music, worst); printf("pattern history: 144,000 steps; Undo keeps %d to %d of a busy pattern, at least %d of the fullest one. %d failed\n", music, most, worst, failed); return failed != 0;
}
