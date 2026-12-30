// Twisted (TG-069 to 072, 075 to 077, 080, 090, 091): pattern tools and track lengths, played by the firmware's own
// sequencer (seq_trace.cpp). "Heard" means: the note-on that reached the sample player or the MIDI output, by tick.
#define TRACE_LIB
#include "seq_trace.cpp"
#include "PatternTools.h"
#include <algorithm>
#include <set>
using namespace PatternTools;
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)
static int half(uint8_t) { return 50; }
static Pattern empty(int steps) { Pattern p; sequencer.clearPattern(&p); Sequencer::setPatternLastStep(&p, uint8_t(steps - 1)); return p; }
static void put(Pattern& p, int t, int s, int note, int vol = -1, int move = -1) { auto& x = p.track[t].step[s]; x.note = int8_t(note); x.volume = int8_t(vol); x.micromove = int8_t(move); }
static bool same(const Pattern& a, const Pattern& b) { return !memcmp(&a, &b, sizeof(a)); }
static Pattern noisy(int steps)
{
    Pattern p = empty(steps);
    for (int t = 0; t < kAllTracks; t++) for (int s = 0; s < steps; s++) if (!rnd(3))
    {
        put(p, t, s, rnd(12) ? 20 + rnd(60) : Sequencer::STEP_NOTE_OFF_DEFAULT, rnd(2) ? rnd(100) + 1 : -1, rnd(2) ? rnd(100) : -1);
        p.track[t].step[s].instrument = uint8_t(rnd(48));
        if (!rnd(3)) p.track[t].step[s].fx[rnd(2)] = { uint8_t(rnd(3) ? Sequencer::fx.FX_TYPE_ROLL : Sequencer::fx.FX_TYPE_MICROMOVE), uint8_t(rnd(100)) };
    } else if (!rnd(9)) p.track[t].step[s].fx[0] = { uint8_t(Sequencer::fx.FX_TYPE_PANNING), 5 };
    if (rnd(2)) for (int t = 1; t < kAllTracks; t++) if (rnd(2)) Sequencer::setTrackLastStep(&p, t, uint8_t(rnd(steps)));
    return p;
}
static Area anyArea(int steps) { int a = rnd(kAllTracks), b = rnd(kAllTracks), c = rnd(steps), d = rnd(steps); return { uint8_t(std::min(a, b)), uint8_t(std::max(a, b)), uint8_t(std::min(c, d)), uint8_t(std::max(c, d)) }; }
static bool outsideSame(const Pattern& a, const Pattern& b, const Area& r)
{
    if (memcmp(&a, &b, offsetof(Pattern, track))) return false;
    for (int t = 0; t < kAllTracks; t++) { if (a.track[t].length != b.track[t].length) return false;
        for (int s = 0; s <= Sequencer::MAXSTEP; s++) if ((t < r.firstTrack || t > r.lastTrack || s < r.firstStep || s > r.lastStep) && memcmp(&a.track[t].step[s], &b.track[t].step[s], sizeof(Step))) return false; }
    return true;
}
static std::vector<Played> play(const Pattern& p, int steps, uint8_t from = 0) { setUp(); card[1] = p; *sequencer.getActualPattern() = p; sequencer.playPattern(from); run(steps * kStepTicks); return played; }
static std::multiset<std::pair<int, int>> notesOf(const Pattern& p, const Area& a, int t) { std::multiset<std::pair<int, int>> m; for (int s = a.firstStep; s <= std::min<int>(a.lastStep, Sequencer::trackLastStep(&p, t)); s++) if (p.track[t].step[s].note != Sequencer::STEP_NOTE_EMPTY) m.insert({ p.track[t].step[s].note, p.track[t].step[s].instrument }); return m; }
constexpr int kT = 12; // ticks of the interrupt in 1/48 of a step

int main()
{
    // ---- time: a step's own micro-move and the effect, as the player hears them
    { bool ok = true, fx = true; const long zero = play([] { auto p = empty(4); put(p, 0, 0, 60); return p; }(), 3)[0].tick;
      for (int k = 0; k < 48; k++) { auto p = empty(4); put(p, 0, 0, 60); setTicks(p.track[0].step[0], k); ok &= ticksOf(p.track[0].step[0]) == k && play(p, 3)[0].tick - zero == k * kT;
        auto q = empty(4); put(q, 0, 0, 60, -1, 77); q.track[0].step[0].fx[k % 2] = { Sequencer::fx.FX_TYPE_MICROMOVE, 50 }; setTicks(q.track[0].step[0], k); fx &= ticksOf(q.track[0].step[0]) == k && std::abs(play(q, 3)[0].tick - zero - k * kT) == 0; }
      CHECK("each of the 48 places in a step is played where it was set, as micro-move and as effect", ok && fx); }
    { bool ok = true; for (int m = 0; m < 100; m++) { auto p = empty(4); put(p, 0, 0, 60, -1, m); ok &= play(p, 3)[0].tick == 11 + ticksOf(p.track[0].step[0]) * kT; } CHECK("every micro-move is read as it is heard", ok); }

    // ---- rotate
    { bool ok = true, out = true, back = true, notes = true; for (int i = 0; i < 3000; i++) { const int steps = 1 + rnd(128); const Pattern p = noisy(steps); const Area a = anyArea(steps); const int by = rnd(300) - 150; Pattern q = p, r; rotate(q, p, a, by, kAll); out &= outsideSame(p, q, a); r = q; rotate(r, q, a, -by, kAll); back &= same(r, p); for (int t = a.firstTrack; t <= a.lastTrack; t++) notes &= notesOf(p, a, t) == notesOf(q, a, t); Pattern z = p; rotate(z, p, a, 0, kAll); ok &= same(z, p); }
      CHECK("rotate: 0 changes nothing", ok); CHECK("rotate: nothing outside the selection changes", out); CHECK("rotate: every note is still there", notes); CHECK("rotate: back again gives the same pattern", back); }
    { auto p = empty(16); put(p, 2, 0, 60); put(p, 2, 15, 62); Pattern q = p; rotate(q, p, { 2, 2, 0, 15 }, 1, kAll); CHECK("rotate by one: the last note comes round to the start", q.track[2].step[1].note == 60 && q.track[2].step[0].note == 62);
      p.track[2].step[0].fx[0] = { 5, 9 }; q = p; rotate(q, p, { 2, 2, 0, 15 }, 1, kNotes); CHECK("rotate notes only: the effect stays", q.track[2].step[0].fx[0].type == 5 && q.track[2].step[1].fx[0].type == 0 && q.track[2].step[1].note == 60); }

    // ---- shift
    { bool out = true, notes = true, zero = true, order = true, fxKept = true; for (int i = 0; i < 4000; i++) { const int steps = 1 + rnd(128); const Pattern p = noisy(steps); const Area a = anyArea(steps); const int by = rnd(3000) - 1500; Pattern q = p; shift(q, p, a, by); out &= outsideSame(p, q, a); int before = 0, after = 0;
        for (int t = a.firstTrack; t <= a.lastTrack; t++) { notes &= notesOf(p, a, t) == notesOf(q, a, t); std::vector<int> x, y; for (int s = a.firstStep; s <= std::min<int>(a.lastStep, Sequencer::trackLastStep(&p, t)); s++) { if (p.track[t].step[s].note != -1) x.push_back(p.track[t].step[s].note); if (q.track[t].step[s].note != -1) y.push_back(q.track[t].step[s].note); before += p.track[t].step[s].fx[0].type == Sequencer::fx.FX_TYPE_PANNING; for (auto& f : q.track[t].step[s].fx) after += f.type == Sequencer::fx.FX_TYPE_PANNING; }
          bool turn = x.empty(); for (size_t k = 0; k < x.size() && !turn; k++) { std::rotate(x.begin(), x.begin() + 1, x.end()); turn = x == y; } order &= turn; }
        fxKept &= after <= before; Pattern z = p; shift(z, p, a, 0); for (int t = 0; t < kAllTracks; t++) for (int s = 0; s < steps; s++) zero &= z.track[t].step[s].note == p.track[t].step[s].note && ticksOf(z.track[t].step[s]) == ticksOf(p.track[t].step[s]); }
      CHECK("shift: nothing outside the selection changes", out); CHECK("shift: no note is lost, whatever the distance", notes); CHECK("shift: the notes stay in their order", order && fxKept); CHECK("shift: 0 leaves every note where it was", zero); }
    { auto p = empty(16); for (int s : { 0, 3, 7, 12 }) put(p, 1, s, 60 + s); auto h0 = play(p, 16); bool ok = true; for (int by : { 1, 17, 47, 48, 60, 100 }) { Pattern q = p; shift(q, p, { 1, 1, 0, 15 }, by); auto h = play(q, 32); for (auto& n : h0) { bool found = false; for (auto& m : h) found |= m.note == n.note && m.tick == n.tick + by * kT; ok &= found; } } CHECK("shift: every note is heard later by exactly the time set, over step ends", ok); }

    // ---- humanise
    { bool out = true, zero = true, repeat = true, inside = true, vol = true, less = true; for (int i = 0; i < 3000; i++) { const int steps = 1 + rnd(64), amount = rnd(101); const Pattern p = noisy(steps); const Area a = anyArea(steps); Pattern q = p, r = p, z = p, l = p; humanise(q, p, a, amount, i, kTiming | kVolume, half); humanise(r, p, a, amount, i, kTiming | kVolume, half); humanise(z, p, a, 0, i, kTiming | kVolume, half); humanise(l, p, a, amount / 2, i, kTiming | kVolume, half); out &= outsideSame(p, q, a); zero &= same(z, p); repeat &= same(q, r);
        for (int t = 0; t < kAllTracks; t++) for (int s = 0; s < steps; s++) { const Step &x = p.track[t].step[s], &y = q.track[t].step[s], &w = l.track[t].step[s]; inside &= x.note == y.note && std::abs(ticksOf(y) - ticksOf(x)) <= amount * 16 / 100; if (x.note >= 0) { const int b = x.volume >= 0 ? x.volume : 50, c = y.volume >= 0 ? y.volume : 50; vol &= std::abs(b - c) <= amount * 30 / 100 && y.volume <= 100; less &= std::abs(ticksOf(w) - ticksOf(x)) <= std::abs(ticksOf(y) - ticksOf(x)) + 1; } } }
      CHECK("humanise: 0 % changes nothing, nothing outside the selection changes", out && zero); CHECK("humanise: the same take is the same again, a lower amount moves less", repeat && less); CHECK("humanise: never further than the amount allows, notes untouched", inside && vol); }

    // ---- mutate
    { bool out = true, zero = true, own = true, locks = true, repeat = true; double change[5] = {}; for (int i = 0; i < 3000; i++) { const int steps = 8 + rnd(56), amount = rnd(101); const Pattern p = noisy(steps); const Area a = anyArea(steps); const uint8_t lock = uint8_t(rnd(32)); Pattern q = p, r = p, z = p, all = p; mutate(q, p, a, amount, i, lock, half); mutate(r, p, a, amount, i, lock, half); mutate(z, p, a, 0, i, 0, half); mutate(all, p, a, 100, i, 31, half); repeat &= same(q, r); zero &= same(z, p) && same(all, p); out &= outsideSame(p, q, a);
        for (int t = a.firstTrack; t <= a.lastTrack; t++) { const auto n = notesOf(p, a, t); for (auto& x : notesOf(q, a, t)) own &= n.count(x) > 0;
          for (int s = a.firstStep; s <= a.lastStep; s++) { const Step &x = p.track[t].step[s], &y = q.track[t].step[s]; if (lock & kRhythm) { locks &= (x.note >= 0) == (y.note >= 0); if (lock & kNotes) locks &= x.note == y.note && x.instrument == y.instrument; if (lock & kVolume) locks &= x.volume == y.volume; if (lock & kEffects) locks &= !memcmp(x.fx, y.fx, sizeof(x.fx)); locks &= x.micromove == y.micromove; } } }
        for (int k = 0; k < 5; k++) { Pattern m = p; mutate(m, p, { 0, 15, 0, uint8_t(steps - 1) }, k * 25, i, 0, half); for (int t = 0; t < kAllTracks; t++) for (int s = 0; s < steps; s++) change[k] += memcmp(&m.track[t].step[s], &p.track[t].step[s], sizeof(Step)) != 0; } }
      CHECK("mutate: 0 % or everything locked changes nothing; nothing outside the selection changes", zero && out); CHECK("mutate: only notes that the track already had", own); CHECK("mutate: what is locked stays", locks); CHECK("mutate: the same take is the same again", repeat); CHECK("mutate: more changes with a higher intensity", change[0] == 0 && change[1] > 0 && change[2] > change[1] && change[3] > change[2] && change[4] > change[3]); }

    // ---- roll, as heard
    { auto p = empty(16); put(p, 0, 0, 60, 80); auto count = [&](int a, int b, Fade f, std::vector<Played>* keep = nullptr) { Pattern q = p; roll(q, p, { 0, 0, 0, 15 }, a, b, f, half); auto h = play(q, 16); if (keep) *keep = h; return (int)h.size(); };
      CHECK("roll: a steady 1, 2, 4 and 16 hits a step, 1 in 2 and 1 in 4", count(2, 2, Fade::none) == 16 && count(3, 3, Fade::none) == 32 && count(5, 5, Fade::none) == 64 && count(9, 9, Fade::none) == 256 && count(1, 1, Fade::none) == 8 && count(0, 0, Fade::none) == 4);
      bool up = true, down = true, loud = true; for (int a = 0; a < kRates; a++) for (int b = 0; b < kRates; b++) { std::vector<Played> h; count(a, b, a < b ? Fade::in : Fade::out, &h); long quarter[4] = {}; for (auto& n : h) quarter[std::min<long>(3, n.tick / (4 * kStepTicks))]++; if (b > a + 2) up &= quarter[0] < quarter[3] && quarter[0] <= quarter[1] && quarter[1] <= quarter[2] && quarter[2] <= quarter[3]; if (b < a - 2) down &= quarter[0] > quarter[3] && quarter[0] >= quarter[1] && quarter[1] >= quarter[2] && quarter[2] >= quarter[3]; if (h.size() > 3) loud &= a < b ? h.front().volume < h.back().volume : h.front().volume > h.back().volume; }
      CHECK("roll: speeds up from any rate to any higher one, by ear", up); CHECK("roll: slows down the same way", down); CHECK("roll: the volume rises or falls", loud); }
    { auto p = empty(32); put(p, 0, 0, 60); Pattern q = p; roll(q, p, { 0, 0, 0, 7 }, 2, 9, Fade::none, half); auto h = play(q, 32); bool after = false; for (auto& n : h) after |= n.tick > 9 * kStepTicks; CHECK("roll: silent after the selection", !after);
      Pattern e = empty(16), f = e; CHECK("roll: a track without a note is left alone", roll(f, e, { 0, 15, 0, 15 }, 2, 5, Fade::none, half) == 0 && same(e, f)); }

    // ---- track lengths
    { bool ok = true; for (int L = 1; L <= 16; L++) for (int track : { 1, 7, 8, 15 }) { auto p = empty(16); put(p, track, 0, 60); p.track[track].step[0].instrument = uint8_t(track < 8 ? 0 : kSampleInstrumentsCount); Sequencer::setTrackLastStep(&p, track, uint8_t(L - 1)); auto h = play(p, 96); ok &= (int)h.size() == (96 + L - 1) / L; for (size_t i = 1; i < h.size(); i++) ok &= h[i].tick - h[i - 1].tick == L * kStepTicks; } CHECK("polymeter: a track of 1 to 16 steps comes round on its own, for six turns of the pattern", ok); }
    { auto p = empty(16); put(p, 0, 0, 40); put(p, 3, 0, 60); put(p, 15, 0, 70); p.track[15].step[0].instrument = kSampleInstrumentsCount; Sequencer::setTrackLastStep(&p, 3, 2); Sequencer::setTrackLastStep(&p, 15, 4); setUp(); card[1] = p; card[2] = empty(16); put(card[2], 0, 0, 41); put(card[2], 3, 0, 61); put(card[2], 15, 0, 71); card[2].track[15].step[0].instrument = kSampleInstrumentsCount; *sequencer.getActualPattern() = p; const uint8_t song[] = { 1, 2, 1, 1 }; memcpy(mtProject.song.playlist, song, 4); sequencer.player.songMode = 1; sequencer.play(); run(16 * 8 * kStepTicks); bool ok = true; std::map<int, std::vector<long>> at; for (auto& n : played) at[n.note].push_back((n.tick - 11) / kStepTicks);
      ok &= at[40] == std::vector<long>({ 0, 32, 48, 64, 96, 112 }) && at[41] == std::vector<long>({ 16, 80 }) && at[61] == at[41] && at[71] == at[41]; for (int turn : { 0, 32, 48, 64, 96, 112 }) for (int s = 0; s < 16; s++) { ok &= (std::count(at[60].begin(), at[60].end(), turn + s) == 1) == (s % 3 == 0); ok &= (std::count(at[70].begin(), at[70].end(), turn + s) == 1) == (s % 5 == 0); } if (!ok) for (auto& [n, v] : at) { printf("  %d:", n); for (long x : v) printf(" %ld", x); puts(""); } CHECK("song: the pattern ends with track 1, every track starts again with the next one", ok); }
    { auto p = empty(16); put(p, 0, 0, 40); put(p, 5, 0, 60); Sequencer::setTrackLastStep(&p, 15, 6); Sequencer::setTrackLastStep(&p, 5, 2); p.track[0].step[9].fx[0].type = Sequencer::fx.FX_TYPE_BREAK_PATTERN; auto h = play(p, 40); std::vector<long> a, b; for (auto& n : h) (n.note == 40 ? a : b).push_back((n.tick - 11) / kStepTicks); CHECK("break pattern: all tracks start again together", a == std::vector<long>({ 0, 10, 20, 30 }) && b == std::vector<long>({ 0, 3, 6, 9, 10, 13, 16, 19, 20, 23, 26, 29, 30, 33, 36, 39 })); }
    { auto p = empty(16); put(p, 3, 0, 60); Sequencer::setTrackLastStep(&p, 3, 4); bool ok = true; for (int from = 0; from < 16; from++) { auto h = play(p, 20, uint8_t(from)); ok &= !h.empty() && (h[0].tick - 11) / kStepTicks == (5 - from % 5) % 5; } CHECK("starting in the middle: every track where it would have been", ok); }
    { bool ok = true; for (int i = 0; i < 600; i++) { auto p = empty(16); for (int t = 0; t < 8; t++) put(p, t, 0, 40 + t); setUp(); *sequencer.getActualPattern() = p; card[1] = p; if (i % 2) { mtProject.song.playlist[0] = mtProject.song.playlist[1] = 1; sequencer.player.songMode = 1; sequencer.play(); } else sequencer.playPattern();
        for (int k = 0; k < 8; k++) { run(rnd(20) * kStepTicks + rnd(kStepTicks)); if (rnd(4)) Sequencer::setTrackLastStep(sequencer.getActualPattern(), 1 + rnd(15), uint8_t(rnd(20))); else for (int t = 1; t < kAllTracks; t++) Sequencer::setTrackLastStep(sequencer.getActualPattern(), t, 15); }
        for (int t = 1; t < kAllTracks; t++) Sequencer::setTrackLastStep(sequencer.getActualPattern(), t, 15); run(2 * kStepTicks); played.clear(); run(64 * kStepTicks); std::map<long, int> at; for (auto& n : played) at[n.tick]++; ok &= played.size() == 32; for (auto& [w, n] : at) ok &= n == 8; }
      CHECK("lengths turned at random while playing, then taken away: all tracks are together again", ok); }
    { auto p = empty(16); put(p, 3, 12, 60); Sequencer::setTrackLastStep(&p, 3, 4); setUp(); *sequencer.getActualPattern() = p; sequencer.setSelection(10, 3, 14, 3); sequencer.playSelection(true); run(20 * kStepTicks); CHECK("a looped selection plays as selected", played.size() == 4); }
    { auto p = empty(16); put(p, 3, 0, 60); Sequencer::setTrackLastStep(&p, 3, 2); for (int s = 0; s < 16; s++) p.track[0].step[s].fx[0] = { Sequencer::fx.FX_TYPE_SWING, 60 }; auto h = play(p, 48); setUp(); *sequencer.getActualPattern() = p; sequencer.playPattern(); std::vector<float> period; for (int s = 0; s < 34; s++) { run(300); period.push_back(sequencer.getTimerPeriod_us()); run(276); } bool ok = period[1] != period[2]; for (int s = 1; s + 2 < 34; s++) ok &= period[s] == period[s + 2]; CHECK("swing goes on evenly over the ends of tracks and pattern", ok && h.size() == 16); }
    { auto p = empty(16); put(p, 0, 0, 40); put(p, 4, 0, 60); for (int t : { 4, 15 }) Sequencer::setTrackLastStep(&p, t, 4); setUp(); *sequencer.getActualPattern() = p; sequencer.enterPerformanceMode(); sequencer.playPattern(); run(80 * kStepTicks); int a = 0, b = 0; for (auto& n : played) (n.note == 40 ? a : b)++; CHECK("Performance mode: own lengths there too", a == 5 && b == 16); }
    { bool ok = true; for (int i = 0; i < 3000; i++) { const int steps = 2 + rnd(62); Pattern p = noisy(steps); std::vector<int> own; for (int t = 0; t < kAllTracks; t++) own.push_back(Sequencer::trackLastStep(&p, t) + 1); const int L = 1 + rnd(128); Pattern q = p; Sequencer::setPatternLastStep(&q, uint8_t(L - 1)); for (int t = 0; t < kAllTracks; t++) ok &= Sequencer::trackLastStep(&q, t) + 1 == (own[t] < steps ? std::min(own[t], L) : L); bool any = false; for (int t = 0; t < kAllTracks; t++) any |= q.track[t].length < q.track[0].length; ok &= any == Sequencer::hasTrackLengths(&q);
        setUp(); *sequencer.getActualPattern() = p; sequencer.expandPattern(); auto* x = sequencer.getActualPattern(); for (int t = 0; t < kAllTracks; t++) ok &= Sequencer::trackLastStep(x, t) + 1 == own[t] * 2; sequencer.shrinkPattern(); for (int t = 0; t < kAllTracks; t++) ok &= Sequencer::trackLastStep(x, t) + 1 == own[t]; for (int t = 0; t < kAllTracks; t++) for (int s = 0; s < steps; s++) ok &= !memcmp(&x->track[t].step[s], &p.track[t].step[s], sizeof(Step)); }
      CHECK("changing the pattern's length, expand and shrink keep the tracks' own lengths", ok); }
    { setUp(); card[1] = empty(16); put(card[1], 2, 0, 60); Sequencer::setTrackLastStep(&card[1], 2, 6); card[2] = empty(32); mtProject.values.allPatternsBitmask[1] = 1; newFileManager.copySongTracks((char*)"W", 1, 2, 2, 5, 1); const Pattern& d = card[2]; CHECK("copying a track in Song mode brings its length along, the others keep theirs", Sequencer::trackLastStep(&d, 5) == 6 && Sequencer::trackLastStep(&d, 4) == 31 && d.track[5].step[0].note == 60); }
    { auto p = empty(16); Sequencer::setTrackLastStep(&p, 3, 4); Pattern old = p; for (auto& t : old.track) t.length = old.track[0].length; Pattern stale = empty(16); stale.track[9].length = 3; CHECK("saved by older firmware: all tracks as long as track 1; its out-of-date bytes are not taken for lengths", Sequencer::trackLastStep(&old, 3) == 15 && Sequencer::trackLastStep(&stale, 9) == 15 && !Sequencer::hasTrackLengths(&stale)); }

    // ---- song sections, against a plain list of (name, slots)
    { bool ok = true; long copies = 0, moves = 0; TwistedSong ts; for (int i = 0; i < 4000; i++)
      { setUp(); ts.init(nullptr); struct Part { std::string name; std::vector<uint8_t> slots; }; std::vector<Part> song; uint16_t length = 0; const int parts = 1 + rnd(8);
        for (int k = 0; k < parts; k++) { Part p{ k || rnd(2) ? "P" + std::to_string(k) : "", {} }; for (int n = 1 + rnd(6); n--;) p.slots.push_back(uint8_t(1 + rnd(200))); if (!p.name.empty()) ts.setSection(uint8_t(length), p.name.c_str()); for (auto x : p.slots) mtProject.song.playlist[length++] = x; song.push_back(p); }
        uint8_t selected = uint8_t(rnd(length)); mtProject.song.playlistPos = uint8_t(rnd(length));
        for (int step = 0; step < 6; step++)
        {
            auto where = [&](int pos) { size_t k = 0; while (pos >= (int)song[k].slots.size()) pos -= (int)song[k++].slots.size(); return std::pair<size_t, int>(k, pos); };
            auto at = [&](size_t k, int in) { int pos = in; for (size_t j = 0; j < k; j++) pos += (int)song[j].slots.size(); return pos; };
            auto [k, in] = where(selected); auto [pk, pin] = where(mtProject.song.playlistPos); const int what = rnd(3); bool did;
            if (what == 0) { did = ts.duplicateSection(selected, length); ok &= did; Part copy = song[k]; if (copy.name.empty()) copy.name = "SECTION"; song.insert(song.begin() + k + 1, copy); if (pk > k) pk++; k++; copies++; }
            else { const bool later = what == 1; did = ts.moveSection(later, selected, length); const size_t o = later ? k + 1 : k - 1; const bool can = later ? k + 1 < song.size() : k > 0; ok &= did == can; if (can) { if (song[std::min(k, o)].name.empty()) song[std::min(k, o)].name = "SECTION"; std::swap(song[k], song[o]); if (pk == k) pk = o; else if (pk == o) pk = k; k = o; moves++; } }
            int pos = 0; for (auto& p : song) { const int d = ts.findSectionStartingAt(uint8_t(pos)); ok &= p.name.empty() ? d < 0 : d >= 0 && p.name == ts.getSectionName(uint8_t(d)); for (auto x : p.slots) ok &= mtProject.song.playlist[pos++] == x; }
            ok &= pos == length && mtProject.song.playlist[length] == 0 && selected == at(k, in) && mtProject.song.playlistPos == at(pk, pin); size_t named = 0; for (auto& p : song) named += !p.name.empty(); ok &= named == ts.getSectionCount();
        } }
      CHECK("sections: copy and move keep every slot, name, the selected slot and the one playing", ok && copies > 5000 && moves > 5000); }
    { setUp(); TwistedSong ts; ts.init(nullptr); uint16_t length = SONG_MAX - 3; for (int i = 0; i < length; i++) mtProject.song.playlist[i] = 1; uint8_t s = 0; ts.setSection(0, "A"); ts.setSection(4, "B"); CHECK("sections: no room in the song, nothing changes", !ts.duplicateSection(s, length) && length == SONG_MAX - 3 && ts.getSectionCount() == 2);
      s = 0; ts.setSection(3, "C"); ts.removeSection(4); CHECK("sections: exactly full works", ts.duplicateSection(s, length) && length == SONG_MAX && s == 3); }
    { setUp(); for (int p = 1; p <= 4; p++) { card[p] = empty(4); put(card[p], 0, 0, 50 + p); } const uint8_t song[] = { 1, 2, 3, 4 }; memcpy(mtProject.song.playlist, song, 4); TwistedSong ts; ts.init(nullptr); ts.setSection(0, "A"); ts.setSection(2, "B"); ts.setSection(3, "C"); *sequencer.getActualPattern() = card[1]; sequencer.player.songMode = 1; sequencer.play(); run(kStepTicks); uint8_t s = 0; ts.moveSection(true, s, 4); run(27 * kStepTicks); std::string heard; for (auto& n : played) heard += char('0' + n.note - 50); CHECK("a section moved while it plays: the song goes on from there in the new order", heard == "1243124"); }

    printf("%s: %d failed\n", failed ? "FAILED" : "passed", failed);
    return failed ? 1 : 0;
}
