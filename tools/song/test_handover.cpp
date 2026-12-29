// Twisted (D2): the change from one song pattern to the next, on a computer. The decisions are the firmware's own source
// (core/FileManager/patternHandover.h); the card, the sequencer's steps and the user around it are played here, with a card
// that is slow, stops answering or can't read a file, at random.
#include "../../core/FileManager/patternHandover.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
struct Pattern { int number, notes; }; // notes: which version of the pattern this is
struct Tracker {
    PatternHandover h; std::map<int, int> card; std::map<int, bool> changed; Pattern playing{ 0, 0 }, buffer{ 0, 0 };
    std::vector<int> song; size_t pos = 0; int length = 32, step = 0; bool exporting = false, ended = false; double bpm = 170;
    long repeats = 0, longest = 0, run = 0, lost = 0, wrong = 0, messages = 0, changes = 0; std::map<int, int> newest;
    int busyMs = 0, loadLeft = -1; bool loadBad = false; int loading = 0;
    void begin(std::vector<int> s) { song = s; for (int p : s) card[p] = newest[p] = 1; playing = { s[0], 1 }; }
    size_t nextPos() const { return (pos + 1) % song.size(); }
    // the main loop, for so many milliseconds
    void mainLoop(int ms, int loadMs, bool bad)
    {
        while (ms-- > 0) {
            if (busyMs > 0) { busyMs--; continue; }
            if (loadLeft > 0 && --loadLeft > 0) continue;
            if (loadLeft == 0) { loadLeft = -1; if (loadBad) messages += h.failed(); else { buffer = { loading, card[loading] }; h.loaded(loading); } continue; }
            if (const int r = h.retiredPattern()) { if (changed[r] && r != playing.number) { if (buffer.number != r) wrong++; card[r] = buffer.notes; changed[r] = false; h.fileWritten(r); } h.retiredSaved(); }
            if (h.pending()) { loading = h.take(); if (changed[playing.number]) { card[playing.number] = playing.notes; changed[playing.number] = false; h.fileWritten(playing.number); } loadLeft = loadMs; loadBad = bad; }
        }
    }
    void edit() { playing.notes = ++newest[playing.number]; changed[playing.number] = true; }
    void oneStep() // the audio interrupt
    {
        const int next = song[nextPos()];
        if (length - 1 - step < PatternHandover::leadSteps((float)bpm) && next != playing.number) h.request(next);
        if (++step < length) return;
        step = 0;
        switch (h.atEnd(next, playing.number, true, exporting)) {
            case PatternHandover::AtEnd::keep: pos = nextPos(); changes++; run = 0; break;
            case PatternHandover::AtEnd::swap: { const int was = playing.number; std::swap(playing, buffer); h.swapped(was); pos = nextPos(); changes++; run = 0; break; }
            case PatternHandover::AtEnd::repeat: h.request(next); repeats++; run++; if (run > longest) longest = run; break;
            case PatternHandover::AtEnd::endExport: ended = true; break; }
        if (playing.number != song[pos]) wrong++;                 // the notes are those of the song position
        if (playing.notes != newest[playing.number]) lost++;      // and with every edit in them
    }
    int stepMs() const { return (int)(15000 / bpm); }
};
int main()
{
    CHECK("lead: 200 ms at least", [] { for (int b = 40; b <= 400; b++) if (PatternHandover::leadSteps((float)b) * 15000.0 / b < 200) return false; return true; }());
    { Tracker t; t.begin({ 1, 2, 3, 3, 1 }); for (int i = 0; i < 32 * 50; i++) { t.mainLoop(t.stepMs(), 20, false); t.oneStep(); }
      CHECK("a quick card: every pattern in turn, no repeat", t.repeats == 0 && t.wrong == 0 && t.changes == 50 && t.pos == 0); }
    { Tracker t; t.begin({ 1, 2 }); for (int i = 0; i < 31; i++) t.oneStep(); t.oneStep(); CHECK("a card that doesn't answer: the pattern plays again, under its own number", t.repeats == 1 && t.playing.number == 1 && t.pos == 0);
      t.mainLoop(400, 300, false); for (int i = 0; i < 31; i++) t.oneStep(); CHECK("and the change waits for the end", t.playing.number == 1); t.oneStep(); CHECK("then it comes, once", t.playing.number == 2 && t.pos == 1 && t.repeats == 1); }
    { Tracker t; t.begin({ 1, 2 }); for (int i = 0; i < 32 * 10; i++) { t.mainLoop(t.stepMs(), 20, true); t.oneStep(); } CHECK("a pattern that can't be read: the song goes on with the last good one, one message", t.repeats == 10 && t.playing.number == 1 && t.messages == 1 && t.wrong == 0);
      for (int i = 0; i < 32; i++) { t.mainLoop(t.stepMs(), 20, false); t.oneStep(); } CHECK("and it recovers", t.playing.number == 2); }
    { Tracker t; t.begin({ 1, 2 }); t.exporting = true; for (int i = 0; i < 32; i++) t.oneStep(); CHECK("export: ends instead of repeating", t.ended && t.repeats == 0); }
    { Tracker t; t.begin({ 1, 2, 1 }); for (int i = 0; i < 30; i++) { t.mainLoop(t.stepMs(), 20, false); t.oneStep(); } t.mainLoop(80, 20, false); t.edit(); t.oneStep(); t.oneStep(); t.mainLoop(100, 20, false);
      CHECK("an edit in the last steps, after the save, still reaches the card", t.card[1] == 2 && t.playing.number == 2); }
    { PatternHandover h; h.request(5); h.take(); h.loaded(5); h.request(7); CHECK("a jump queued late replaces the pattern that was fetched", h.pending() && h.atEnd(5, 1, true, false) == PatternHandover::AtEnd::repeat); h.take(); h.loaded(5); CHECK("a load that was overtaken doesn't count", h.atEnd(7, 1, true, false) == PatternHandover::AtEnd::repeat); h.loaded(7); CHECK("the right one does", h.atEnd(7, 1, true, false) == PatternHandover::AtEnd::swap);
      h.bufferTaken(); CHECK("buffer used for a performance track: asked for again", h.pending() && h.atEnd(7, 1, true, false) != PatternHandover::AtEnd::swap); h.take(); h.loaded(7); h.fileWritten(7); CHECK("a linked variation updated on the card: read again", h.pending()); h.take(); h.loaded(7); h.stopped(); h.request(7); CHECK("after a stop: read again", h.pending()); }
    long steps = 0, rep = 0, chg = 0, wrong = 0, lost = 0, worst = 0;
    for (int seed = 1; seed <= 2000; seed++) {
        srand(seed); Tracker t; std::vector<int> s; for (int i = 0, n = 1 + rand() % 8; i < n; i++) s.push_back(1 + rand() % 5); t.begin(s); t.bpm = 60 + rand() % 240; t.length = 1 + rand() % 64;
        for (int i = 0; i < 3000; i++) { if (rand() % 40 == 0) t.edit(); if (rand() % 60 == 0) t.busyMs = rand() % 1100; t.mainLoop(t.stepMs(), 5 + rand() % 120, rand() % 25 == 0); t.oneStep(); }
        steps += 3000; rep += t.repeats; chg += t.changes; wrong += t.wrong; lost += t.lost; worst = std::max(worst, t.longest); }
    printf("      2000 songs, %ld steps, card stalls up to 1.1 s: %ld changes, %ld repeats\n", steps, chg, rep);
    CHECK("random songs: never the wrong notes for the song position", wrong == 0); CHECK("random songs: no edit is ever lost", lost == 0);
    printf("handover: %d failed\n", failed); return failed != 0;
}
