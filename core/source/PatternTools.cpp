#include "PatternTools.h"
#include "ConstantValues/ampLogarythmicValues.h"

#if TW_PATTERN_TOOLS

#include <algorithm>

namespace PatternTools
{
namespace
{
using Fx = Sequencer::strFxConsts;
constexpr int kMaxSteps = Sequencer::MAXSTEP + 1;

// Always the same numbers for the same take, whatever else is set
struct Dice
{
    uint32_t x;
    explicit Dice(uint32_t take, uint32_t track) : x((take + 1) * 2654435761u ^ (track + 1) * 40503u * 65537u)
    {
        for (int i = 0; i < 4; i++)
            next();
    }
    uint32_t next()
    {
        if (x == 0)
            x = 1;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        return x;
    }
    int below(int n) { return (int)((next() >> 8) % (uint32_t)n); }
};

bool hasNote(const Step& s) { return s.note >= 0; }
bool isOff(const Step& s) { return s.note == Sequencer::STEP_NOTE_OFF_DEFAULT || s.note == Sequencer::STEP_NOTE_OFF_CUT || s.note == Sequencer::STEP_NOTE_OFF_FADE; }

void clear(Step& s)
{
    s.note = Sequencer::STEP_NOTE_EMPTY;
    s.instrument = 0;
    s.fx[0] = { 0, 0 };
    s.fx[1] = { 0, 0 };
    s.volume = Sequencer::STEP_VELO_DEFAULT;
    s.micromove = -1;
}

// The last step of the area that this track plays, below the first if it plays none
int endOf(const Pattern& p, const Area& a, int track) { return std::min<int>(a.lastStep, Sequencer::trackLastStep(&p, track)); }

int volume(const Step& s, int (*volumeOf)(uint8_t)) { return s.volume >= 0 ? s.volume : std::clamp(volumeOf(s.instrument), 0, 100); }

// The slot used, -1: both are taken
int addFx(Step& s, uint8_t type, uint8_t value)
{
    for (int i = 0; i < Sequencer::kStepFxSlots; i++)
        if (s.fx[i].type == Fx::FX_TYPE_NONE || s.fx[i].type == type)
        {
            s.fx[i] = { type, value };
            return i;
        }
    return -1;
}

// A roll of one step: it sounds until something ends it, so an empty step after it gets the end. false: no room for that
bool ratchet(Step& s, Step& next, uint8_t rate)
{
    Step with = s;
    const int slot = addFx(with, Fx::FX_TYPE_ROLL, rate);
    if (slot < 0)
        return false;
    if (next.note == Sequencer::STEP_NOTE_EMPTY)
    {
        if (next.fx[slot].type != Fx::FX_TYPE_NONE)
            return false;
        next.fx[slot] = { (uint8_t)Fx::FX_TYPE_OFF, 0 };
    }
    s = with;
    return true;
}

bool isHeld(int step, Hold hold) { return (hold != Hold::none && step % 16 == 0) || (hold == Hold::backbeat && (step % 16 == 4 || step % 16 == 12)); }
} // namespace

// As the player times them: a micro-move of 0 is already 1/48 late, 99 is the whole step
static int ticksOfMove(int move) { return move < 0 ? 0 : 1 + (move + 1) * 47 / 100; }
static int moveOfTicks(int ticks) { return ticks <= 0 ? -1 : std::max(((ticks - 1) * 100 + 46) / 47 - 1, 0); }

int ticksOf(const Step& s)
{
    for (const auto& f : s.fx) // the player takes the effect in slot 0, else that in slot 1, else the step's own
        if (f.type == Fx::FX_TYPE_MICROMOVE)
            return ticksOfMove(f.value);
    return ticksOfMove(s.micromove);
}

void setTicks(Step& s, int ticks)
{
    const int move = moveOfTicks(std::clamp(ticks, 0, kTicks - 1));
    bool fx = false;
    for (auto& f : s.fx)
        if (f.type == Fx::FX_TYPE_MICROMOVE)
        {
            if (move < 0)
                f = { 0, 0 }; // the effect can't say "on the grid"
            else
                f.value = (uint8_t)move;
            fx = move >= 0;
        }
    if (!fx)
        s.micromove = (int8_t)move;
}

void rotate(Pattern& to, const Pattern& from, const Area& a, int steps, uint8_t parts)
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        const int n = endOf(from, a, t) - a.firstStep + 1;
        if (n < 2)
            continue;
        const int by = ((steps % n) + n) % n;
        for (int i = 0; i < n; i++)
        {
            const Step& s = from.track[t].step[a.firstStep + i];
            Step& d = to.track[t].step[a.firstStep + (i + by) % n];
            if (parts & kNotes)
            {
                d.note = s.note;
                d.instrument = s.instrument;
            }
            if (parts & kVolume)
                d.volume = s.volume;
            if (parts & kTiming)
                d.micromove = s.micromove;
            if (parts & kEffects)
                for (int f = 0; f < Sequencer::kStepFxSlots; f++)
                    d.fx[f] = s.fx[f];
        }
    }
}

// Whole notes move, with everything on their step. All go equally far, so two can only meet when the first one leaves its
// step and the second does not: then the first waits on the last tick of its own step. No note is ever lost.
void shift(Pattern& to, const Pattern& from, const Area& a, int ticks)
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        const int n = endOf(from, a, t) - a.firstStep + 1;
        if (n < 1)
            continue;
        const int all = n * kTicks;
        if (ticks % all == 0)
            continue;
        const int by = ((ticks % all) + all) % all, whole = by / kTicks, rest = by % kTicks;
        const Step* s = &from.track[t].step[a.firstStep];
        Step* d = &to.track[t].step[a.firstStep];
        int late[kMaxSteps]; // -1: no note
        for (int i = 0; i < n; i++)
            late[i] = hasNote(s[i]) || isOff(s[i]) ? ticksOf(s[i]) + rest : -1;
        for (bool again = true; again;)
        {
            again = false;
            for (int i = 0; i < n; i++)
            {
                const int next = late[(i + 1) % n];
                if (late[i] >= kTicks && next >= 0 && next < kTicks)
                {
                    late[i] = kTicks - 1;
                    again = true;
                }
            }
        }
        for (int i = 0; i < n; i++) // what stays: steps with effects or a volume and no note
            if (late[i] >= 0)
                clear(d[i]);
        for (int i = 0; i < n; i++)
        {
            if (late[i] < 0)
                continue;
            Step& place = d[(i + whole + late[i] / kTicks) % n];
            const Step stays = place;
            place = s[i];
            for (const auto& f : stays.fx)
                if (f.type != Fx::FX_TYPE_NONE)
                    for (auto& mine : place.fx)
                        if (mine.type == Fx::FX_TYPE_NONE)
                        {
                            mine = f;
                            break;
                        }
            setTicks(place, late[i] % kTicks);
        }
    }
}

// A pattern can only play a note later than its step, never earlier: notes on the grid drift later
void humanise(Pattern& to, const Pattern& from, const Area& a, int amount, uint32_t take, uint8_t parts, int (*volumeOf)(uint8_t))
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, (uint32_t)t);
        const int end = endOf(from, a, t);
        for (int i = a.firstStep; i <= end; i++)
        {
            const int time = dice.below(2001) - 1000, loud = dice.below(2001) - 1000;
            const Step& s = from.track[t].step[i];
            Step& d = to.track[t].step[i];
            if (!hasNote(s))
                continue;
            if ((parts & kTiming) && amount > 0)
            {
                const int was = ticksOf(s);
                const int by = (was == 0 ? std::abs(time) : time) * amount * 16 / 100000; // a third of a step at most
                if (by != 0)
                    setTicks(d, was + by);
            }
            if ((parts & kVolume) && amount > 0)
            {
                const int was = volume(s, volumeOf), by = loud * amount * 30 / 100000;
                if (by != 0 && was > 0)
                    d.volume = (int8_t)std::clamp(was + by, 1, 100);
            }
        }
    }
}

// New notes, volumes and effects come from the same track of the selection: slices stay slices, a line stays in its key.
// Every step has its dice thrown whether they are used or not: a higher amount keeps the changes of a lower one.
void mutate(Pattern& to, const Pattern& from, const Area& a, int amount, uint32_t take, uint8_t locked, int (*volumeOf)(uint8_t))
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, (uint32_t)t);
        const int end = endOf(from, a, t);
        uint8_t notes[kMaxSteps], effects[kMaxSteps];
        int noteCount = 0, effectCount = 0;
        for (int i = a.firstStep; i <= end; i++)
        {
            const Step& s = from.track[t].step[i];
            if (!hasNote(s))
                continue;
            notes[noteCount++] = (uint8_t)i;
            if (s.fx[0].type != Fx::FX_TYPE_NONE || s.fx[1].type != Fx::FX_TYPE_NONE)
                effects[effectCount++] = (uint8_t)i;
        }
        if (noteCount == 0)
            continue;
        // The rhythm first: a note changes places with a step near it. The other changes then go by the place.
        if (!(locked & kRhythm))
            for (int i = a.firstStep; i <= end; i++)
            {
                const int chance = dice.below(100), way = dice.below(4), what = dice.below(6);
                const int other = i + (way < 2 ? -1 : 1) * (way % 2 ? 1 : 2);
                if (chance * 2 >= amount || other < a.firstStep || other > end)
                    continue;
                Step& x = to.track[t].step[i];
                Step& y = to.track[t].step[other];
                if (what < 4 && (hasNote(x) || hasNote(y)))
                    std::swap(x, y);
                else if (what == 4 && hasNote(x) && y.note == Sequencer::STEP_NOTE_EMPTY && !y.hasAnyFx())
                {
                    y = x; // a ghost note beside it
                    if (!(locked & kVolume))
                        y.volume = (int8_t)std::max(1, volume(x, volumeOf) * 45 / 100);
                }
                else if (what == 5 && hasNote(x) && i != notes[0])
                    clear(x);
            }
        for (int i = a.firstStep; i <= end; i++)
        {
            const int noteChance = dice.below(100), noteFrom = dice.below(noteCount);
            const int loudChance = dice.below(100), loud = dice.below(3), by = dice.below(25) + 10;
            const int fxChance = dice.below(100), fxWhat = dice.below(3), fxFrom = dice.below(std::max(effectCount, 1)), rate = dice.below(3);
            Step& d = to.track[t].step[i];
            if (!hasNote(d))
                continue;
            if (!(locked & kNotes) && noteChance * 10 < amount * 7)
            {
                const Step& s = from.track[t].step[notes[noteFrom]];
                d.note = s.note;
                d.instrument = s.instrument;
            }
            if (!(locked & kVolume) && loudChance * 10 < amount * 7)
                d.volume = (int8_t)std::clamp(volume(d, volumeOf) + (loud == 0 ? by / 2 : -by), 5, 100);
            if (!(locked & kEffects) && fxChance * 10 < amount * 4)
            {
                if (fxWhat == 0 && effectCount > 0)
                    for (int f = 0; f < Sequencer::kStepFxSlots; f++)
                        d.fx[f] = from.track[t].step[effects[fxFrom]].fx[f];
                else if (fxWhat == 1)
                {
                    // One step long: a roll sounds until something ends it
                    if (i < end) // at the end it would go on outside the area
                        ratchet(to.track[t].step[i], to.track[t].step[i + 1], (uint8_t)(Fx::ROLL_PERIOD_1_2 + rate));
                }
                else if (fxWhat == 2)
                    for (auto& f : d.fx)
                        if (f.type != Fx::FX_TYPE_MICROMOVE)
                            f = { 0, 0 };
            }
        }
    }
}

const char* const kRateNames[kRates] = { "1 in 4", "1 in 2", "1", "2", "3", "4", "6", "8", "12", "16" };

int roll(Pattern& to, const Pattern& from, const Area& a, int startRate, int endRate, Fade fade, int (*volumeOf)(uint8_t))
{
    int written = 0;
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        const int end = endOf(from, a, t), n = end - a.firstStep + 1;
        const Step* note = nullptr;
        for (int i = a.firstStep; i <= end && !note; i++)
            if (hasNote(from.track[t].step[i]))
                note = &from.track[t].step[i];
        if (!note)
            continue;
        written++;
        Step one = *note;
        for (auto& f : one.fx)
            if (f.type == Fx::FX_TYPE_ROLL || f.type == Fx::FX_TYPE_MICROMOVE)
                f = { 0, 0 };
        const int slot = one.fx[0].type != Fx::FX_TYPE_NONE && one.fx[1].type == Fx::FX_TYPE_NONE ? 1 : 0;
        setTicks(one, 0);
        const int full = volume(one, volumeOf);
        int phase = 4; // quarters of a hit that are due
        bool rolling = false;
        for (int i = 0; i < n; i++)
        {
            const int rate = n == 1 ? startRate : (startRate * (n - 1 - i) + endRate * i + (n - 1) / 2) / (n - 1);
            Step& d = to.track[t].step[a.firstStep + i];
            clear(d);
            if (rate >= 2 || phase >= 4)
            {
                d = one;
                if (fade != Fade::none && n > 1)
                    d.volume = (int8_t)std::max(1, full * (30 + 70 * (fade == Fade::in ? i : n - 1 - i) / (n - 1)) / 100);
                if (rate > 2)
                    d.fx[slot] = { (uint8_t)Fx::FX_TYPE_ROLL, (uint8_t)(Fx::ROLL_PERIOD_1_2 + rate - 3) };
                rolling = rate > 2;
                phase = 0;
            }
            else if (rolling)
            {
                d.fx[slot] = { (uint8_t)Fx::FX_TYPE_OFF, 0 }; // or the last roll would go on
                rolling = false;
            }
            phase += rate == 0 ? 1 : rate == 1 ? 2 : 4;
        }
        // A roll sounds until the next note: end it after the selection if nothing there does
        if (rolling)
        {
            Step& after = to.track[t].step[(end + 1) % (Sequencer::trackLastStep(&from, t) + 1)];
            if (after.note == Sequencer::STEP_NOTE_EMPTY && !after.hasAnyFx())
                after.fx[slot] = { (uint8_t)Fx::FX_TYPE_OFF, 0 };
        }
    }
    return written;
}

//------------------------------------------------------------------------------ groove
const char* const kGrooveNames[kGrooves] = { "Straight", "Swing 54", "Swing 58", "Swing 62", "Swing 66", "2-Step", "Lazy Snare", "Roller", "Drag", "Bounce" };

namespace
{
struct Ready
{
    uint8_t late[4]; // of a beat
    uint8_t accent[4];
    uint8_t backbeat, backbeatAccent; // the 1/16 on beats 2 and 4
};
// Swing: the second 1/16 of a pair comes at so many % of the pair. 50 is straight, 66 is a triplet
const Ready kReady[kGrooves] = {
    { { 0, 0, 0, 0 }, { 100, 100, 100, 100 }, 0, 100 },
    { { 0, 4, 0, 4 }, { 100, 100, 100, 100 }, 0, 100 },
    { { 0, 8, 0, 8 }, { 100, 100, 100, 100 }, 0, 100 },
    { { 0, 12, 0, 12 }, { 100, 100, 100, 100 }, 0, 100 },
    { { 0, 15, 0, 15 }, { 100, 100, 100, 100 }, 0, 100 },
    { { 0, 11, 2, 13 }, { 100, 75, 90, 85 }, 0, 110 },
    { { 0, 3, 0, 3 }, { 100, 80, 95, 80 }, 7, 105 },
    { { 0, 5, 1, 4 }, { 100, 60, 85, 70 }, 0, 110 },
    { { 2, 9, 6, 12 }, { 100, 80, 90, 80 }, 9, 100 },
    { { 0, 7, 3, 10 }, { 110, 65, 100, 75 }, 2, 115 },
};
} // namespace

void readyGroove(Groove& g, int which)
{
    const Ready& r = kReady[std::clamp(which, 0, kGrooves - 1)];
    for (int i = 0; i < Groove::kPlaces; i++)
    {
        const bool back = i == 4 || i == 12;
        g.late[i] = back ? r.backbeat : r.late[i % 4];
        g.accent[i] = back ? r.backbeatAccent : r.accent[i % 4];
    }
}

int takeGroove(Groove& g, const Pattern& from, const Area& a, int (*volumeOf)(uint8_t))
{
    int late[Groove::kPlaces] = {}, loud[Groove::kPlaces] = {}, count[Groove::kPlaces] = {}, all = 0, allLoud = 0;
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
        for (int i = a.firstStep, end = endOf(from, a, t); i <= end; i++)
        {
            const Step& s = from.track[t].step[i];
            if (!hasNote(s))
                continue;
            late[i % Groove::kPlaces] += ticksOf(s);
            loud[i % Groove::kPlaces] += volume(s, volumeOf);
            count[i % Groove::kPlaces]++;
            allLoud += volume(s, volumeOf);
            all++;
        }
    for (int i = 0; i < Groove::kPlaces; i++)
    {
        g.late[i] = count[i] ? (uint8_t)((late[i] + count[i] / 2) / count[i]) : Groove::kNothing;
        g.accent[i] = count[i] && allLoud > 0 ? (uint8_t)std::clamp(loud[i] * all * 100 / count[i] / allLoud, 1, 200) : Groove::kNothing;
    }
    return all;
}

void applyGroove(Pattern& to, const Pattern& from, const Area& a, const Groove& g, int amount, uint8_t parts, int (*volumeOf)(uint8_t))
{
    if (amount <= 0)
        return;
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
        for (int i = a.firstStep, end = endOf(from, a, t); i <= end; i++)
        {
            const Step& s = from.track[t].step[i];
            const uint8_t late = g.late[i % Groove::kPlaces], accent = g.accent[i % Groove::kPlaces];
            if (!hasNote(s))
                continue;
            Step& d = to.track[t].step[i];
            if ((parts & kTiming) && late < kTicks)
            {
                const int was = ticksOf(s), by = (late - was) * amount;
                if (by != 0)
                    setTicks(d, was + (by + (by > 0 ? 50 : -50)) / 100);
            }
            if ((parts & kVolume) && accent != Groove::kNothing && accent != 100)
            {
                const int was = volume(s, volumeOf);
                if (was > 0)
                    d.volume = (int8_t)std::clamp(was + was * (accent - 100) * amount / 10000, 1, 100);
            }
        }
}

//------------------------------------------------------------------------------ breaks
void rearrange(Pattern& to, const Pattern& from, const Area& a, int block, int amount, int repeats, uint32_t take, Hold hold)
{
    const int blocks = (a.lastStep - a.firstStep + 1) / std::max(block, 1);
    if (blocks < 2)
        return;
    Dice dice(take, 0); // one for all tracks: layers stay together
    int before = 0;     // the block that was put before this one
    for (int k = 0; k < blocks; k++)
    {
        const int chance = dice.below(100), other = dice.below(blocks - 1), again = dice.below(100);
        const int first = a.firstStep + k * block;
        bool stays = chance >= amount;
        for (int i = first; i < first + block && !stays; i++)
            stays = isHeld(i, hold);
        int source = k;
        if (!stays)
            source = k > 0 && again < repeats ? before : other + (other >= k);
        before = source;
        if (source == k)
            continue;
        for (int t = a.firstTrack; t <= a.lastTrack; t++)
        {
            const int end = endOf(from, a, t);
            for (int i = 0; i < block; i++) // a shorter track only takes from the steps it plays
                if (first + i <= end && a.firstStep + source * block + i <= end)
                    to.track[t].step[first + i] = from.track[t].step[a.firstStep + source * block + i];
        }
    }
}

void ghosts(Pattern& to, const Pattern& from, const Area& a, int amount, int level, int late, uint32_t take, int (*volumeOf)(uint8_t))
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, (uint32_t)t);
        const int end = endOf(from, a, t);
        for (int i = a.firstStep; i <= end; i++)
        {
            const int chance = dice.below(100), side = dice.below(3), softer = dice.below(26), drag = dice.below(late + 1);
            const Step& here = from.track[t].step[i];
            if (here.note != Sequencer::STEP_NOTE_EMPTY || here.fx[0].type != Fx::FX_TYPE_NONE || here.fx[1].type != Fx::FX_TYPE_NONE || here.volume >= 0)
                continue;
            // Mostly between the 1/8s, hardly ever on the beat
            const int often = i % 2 ? 100 : i % 4 ? 45 : 12;
            if (chance * 100 >= amount * often)
                continue;
            const Step* hit = nullptr;
            for (int k = 0; k < 4 && !hit; k++) // the hit before, the one after, then two steps away
            {
                const int at = i + ((k % 2 == 0) == (side < 2) ? -1 : 1) * (1 + k / 2);
                if (at >= a.firstStep && at <= end && hasNote(from.track[t].step[at]))
                    hit = &from.track[t].step[at];
            }
            if (!hit)
                continue;
            Step& d = to.track[t].step[i];
            d.note = hit->note;
            d.instrument = hit->instrument;
            for (int f = 0; f < Sequencer::kStepFxSlots; f++) // the slice comes along; rolls and moves don't
                if (hit->fx[f].type == Fx::FX_TYPE_SAMPLE_SLICE || hit->fx[f].type == Fx::FX_TYPE_POSITION)
                    d.fx[f] = hit->fx[f];
            d.volume = (int8_t)std::clamp(volume(*hit, volumeOf) * level * (100 - softer) / 10000, 1, 100);
            setTicks(d, drag);
        }
    }
}

// The slice a step plays, -1: none
static int sliceOf(const Step& s, const Slices& with)
{
    for (const auto& f : s.fx)
        if (f.type == Fx::FX_TYPE_SAMPLE_SLICE)
            return std::min<int>(f.value, with.count - 1);
    return with.notes ? std::clamp(s.note - FIRST_BEAT_SLICE_NOTE, 0, with.count - 1) : with.selected;
}

void slices(Pattern& to, const Pattern& from, const Area& a, int amount, uint32_t take, Choice choice, Hold hold, Slices (*slicesOf)(uint8_t))
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, (uint32_t)t);
        const int end = endOf(from, a, t);
        for (int i = a.firstStep; i <= end; i++)
        {
            const int chance = dice.below(100), any = dice.below(5040), one = dice.below(5), two = dice.below(5); // always four
            const Step& s = from.track[t].step[i];
            if (!hasNote(s) || chance >= amount || isHeld(i, hold))
                continue;
            const Slices with = slicesOf(s.instrument);
            if (with.count < 2)
                continue;
            int slice = any % with.count;
            if (choice == Choice::near)
            {
                const int by = one + two == 4 ? (any & 1 ? 1 : -1) : one + two - 4; // -4 to 4, never the same one
                slice = ((sliceOf(s, with) + by) % with.count + with.count) % with.count;
            }
            else if (choice == Choice::played)
            {
                int number = 0;
                for (int k = a.firstStep; k <= end; k++)
                    number += hasNote(from.track[t].step[k]) && from.track[t].step[k].instrument == s.instrument;
                number = any % number;
                for (int k = a.firstStep; k <= end; k++)
                    if (hasNote(from.track[t].step[k]) && from.track[t].step[k].instrument == s.instrument && number-- == 0)
                        slice = sliceOf(from.track[t].step[k], with);
            }
            Step& d = to.track[t].step[i];
            bool byEffect = !with.notes;
            for (const auto& f : s.fx)
                byEffect |= f.type == Fx::FX_TYPE_SAMPLE_SLICE;
            if (byEffect)
            {
                for (auto& f : d.fx) // the one that is there, in whichever slot
                    if (f.type == Fx::FX_TYPE_SAMPLE_SLICE)
                    {
                        f.value = (uint8_t)slice;
                        byEffect = false;
                        break;
                    }
                if (byEffect)
                    addFx(d, Fx::FX_TYPE_SAMPLE_SLICE, (uint8_t)slice);
            }
            else
                d.note = (int8_t)(FIRST_BEAT_SLICE_NOTE + slice);
        }
    }
}

const char* const kRatchetNames[kRatchets] = { "2", "3", "4", "6", "8", "12" };

void ratchets(Pattern& to, const Pattern& from, const Area& a, int amount, uint32_t take, int most, int where)
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, (uint32_t)t);
        const int end = endOf(from, a, t);
        for (int i = a.firstStep; i < end; i++)
        {
            const int chance = dice.below(100), rate = dice.below(60) % (std::clamp(most, 0, kRatchets - 1) + 1);
            const Step& s = from.track[t].step[i];
            const bool here = where == 0 || (where == 1 ? i % 4 != 0 : i % 16 >= 12);
            if (!hasNote(s) || !here || chance >= amount || s.fx[0].type == Fx::FX_TYPE_ROLL || s.fx[1].type == Fx::FX_TYPE_ROLL)
                continue;
            ratchet(to.track[t].step[i], to.track[t].step[i + 1], (uint8_t)(Fx::ROLL_PERIOD_1_2 + rate));
        }
    }
}

const char* const kConditionNames[kConditions] = { "75 %", "50 %", "25 %", "1st of 2", "2nd of 2", "1st of 4", "4th of 4", "Not 4th", "Not last", "Any" };

void conditions(Pattern& to, const Pattern& from, const Area& a, int amount, uint32_t take, int which, int where)
{
    constexpr int kCycle = Fx::CHANCE_CYCLE_STEPS;
    static constexpr uint8_t kValues[kConditions - 1] = { 75, 50, 25, Fx::CHANCE_PLAY_SKIP_START, Fx::CHANCE_SKIP_PLAY_START, Fx::CHANCE_PLAY_SKIP_START + 2,
                                                          Fx::CHANCE_SKIP_PLAY_START + 2 * kCycle, Fx::CHANCE_PLAY_SKIP_START + 2 * kCycle, Fx::CHANCE_NOT_LAST };
    which = std::clamp(which, 0, kConditions - 1);
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, (uint32_t)t);
        const int end = endOf(from, a, t);
        for (int i = a.firstStep; i <= end; i++)
        {
            const int chance = dice.below(100), any = dice.below(kConditions - 2); // "Not last" needs one before it
            const Step& s = from.track[t].step[i];
            const bool here = where == 0 || (where == 1 ? i % 4 != 0 : i % 16 >= 12);
            if (!hasNote(s) || !here || chance >= amount || s.fx[0].type == Fx::FX_TYPE_CHANCE || s.fx[1].type == Fx::FX_TYPE_CHANCE)
                continue;
            addFx(to.track[t].step[i], Fx::FX_TYPE_CHANCE, kValues[which == kConditions - 1 ? any : which]);
        }
    }
}

void bringBack(Pattern& to, const Pattern&, const Pattern& other, const Area& a)
{
    const int last = to.track[0].length;
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        for (int i = a.firstStep; i <= a.lastStep; i++)
            to.track[t].step[i] = other.track[t].step[i];
        if (t > 0 && a.firstStep == 0 && a.lastStep >= last)
        {
            const int own = Sequencer::trackLastStep(&other, t);
            Sequencer::setTrackLastStep(&to, t, (uint8_t)(own >= other.track[0].length ? last : std::min(own, last)));
        }
    }
}

int paste(Pattern& to, const Pattern&, const Pattern& clip, const Area& held, const Area& a, bool fill)
{
    const int steps = held.lastStep - held.firstStep + 1, last = to.track[0].length;
    const int end = fill ? std::min<int>(a.lastStep, last) : std::min(a.firstStep + steps - 1, last);
    int written = 0;
    for (int t = held.firstTrack; t <= held.lastTrack; t++)
    {
        const int d = a.firstTrack + t - held.firstTrack;
        if (d >= kAllTracks || (d < kSampleTracks) != (t < kSampleTracks))
            continue;
        for (int i = a.firstStep; i <= end; i++)
            to.track[d].step[i] = clip.track[t].step[held.firstStep + (i - a.firstStep) % steps];
        written++;
    }
    return written;
}

void morph(Pattern& to, const Pattern& from, const Pattern& other, const Area& a, int amount, int block, bool together, uint32_t take)
{
    block = std::max(block, 1);
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        Dice dice(take, together ? 0 : (uint32_t)t);
        const int end = endOf(from, a, t), length = Sequencer::trackLastStep(&other, t) + 1;
        bool taken = false;
        for (int i = a.firstStep; i <= a.lastStep; i++)
        {
            if (i == a.firstStep || i % block == 0)
                taken = dice.below(100) < amount;
            if (taken && i <= end)
                to.track[t].step[i] = other.track[t].step[i % length]; // a shorter pattern goes round
        }
    }
}

FreezePlan freezePlan(const Pattern& p, const Area& a, int sampleTracks)
{
    FreezePlan plan;
    sampleTracks = std::min(sampleTracks, (int)kSampleTracks);
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        bool midi = false;
        for (int i = a.firstStep; i <= endOf(p, a, t); i++)
        {
            const Step& s = p.track[t].step[i];
            midi |= s.note != Sequencer::STEP_NOTE_EMPTY && isMidiInstrument(s.instrument);
            if (!hasNote(s))
                continue;
            plan.samples |= isSampleInstrument(s.instrument);
            if (isSynthInstrument(s.instrument))
                plan.synths |= 1 << instrumentIdxToSynthIdx(s.instrument);
        }
        if (plan.track < 0 && t < sampleTracks && !midi)
            plan.track = (int8_t)t;
    }
    for (int t = 0; t < sampleTracks && plan.track < 0; t++)
    {
        bool empty = t < a.firstTrack || t > a.lastTrack;
        for (int i = 0; i <= Sequencer::trackLastStep(&p, t) && empty; i++)
            empty = p.track[t].step[i].note == Sequencer::STEP_NOTE_EMPTY;
        if (empty)
            plan.track = (int8_t)t;
    }
    return plan;
}

static bool survives(uint8_t effect) // of a frozen step: what the rest of the pattern or a MIDI device hears
{
    switch (effect)
    {
        case Fx::FX_TYPE_TEMPO:
        case Fx::FX_TYPE_SWING:
        case Fx::FX_TYPE_BREAK_PATTERN:
        case Fx::FX_TYPE_SEND_CC_A:
        case Fx::FX_TYPE_SEND_CC_B:
        case Fx::FX_TYPE_SEND_CC_C:
        case Fx::FX_TYPE_SEND_CC_D:
        case Fx::FX_TYPE_SEND_CC_E:
        case Fx::FX_TYPE_SEND_CC_F: return true;
        default: return false;
    }
}

void freeze(Pattern& to, const Pattern& from, const Area& a, int track, uint8_t instrument)
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
        for (int i = a.firstStep; i <= endOf(from, a, t); i++)
        {
            const Step& was = from.track[t].step[i];
            if (was.note != Sequencer::STEP_NOTE_EMPTY && isMidiInstrument(was.instrument))
                continue;
            Step& s = to.track[t].step[i];
            clear(s);
            for (int k = 0; k < 2; k++)
                if (survives(was.fx[k].type))
                    s.fx[k] = was.fx[k];
        }
    Step& s = to.track[track].step[a.firstStep];
    s.note = Sequencer::STEP_NOTE_DEFAULT;
    s.instrument = instrument;
    s.volume = Sequencer::STEP_VELO_DEFAULT;
}

void unfreeze(Pattern& to, const Pattern&, const Pattern& before, const Area& a, int track)
{
    for (int t = 0; t < kAllTracks; t++)
        for (int i = a.firstStep; i <= a.lastStep && ((t >= a.firstTrack && t <= a.lastTrack) || t == track); i++)
            to.track[t].step[i] = before.track[t].step[i];
}

namespace
{
bool stays(const Step& s) { return s.note != Sequencer::STEP_NOTE_EMPTY && isMidiInstrument(s.instrument); } // freeze() leaves it
bool isEmpty(const Step& s) { return s.note == Sequencer::STEP_NOTE_EMPTY && s.fx[0].type == 0 && s.fx[1].type == 0 && s.volume == Sequencer::STEP_VELO_DEFAULT; }
} // namespace

void clearStep(Pattern& p, int track, int step) { clear(p.track[track].step[step]); }

int changedSince(const Pattern& now, const Pattern& before, const Area& a, int track, uint8_t instrument)
{
    int changed = 0;
    for (int t = 0; t < kAllTracks; t++)
    {
        const bool inside = t >= a.firstTrack && t <= a.lastTrack;
        for (int i = a.firstStep; i <= a.lastStep && (inside || t == track); i++)
        {
            Step want = before.track[t].step[i];
            if (inside && i <= endOf(before, a, t) && !stays(want)) // as freeze() made it
            {
                const Step was = want;
                clear(want);
                for (int k = 0; k < 2; k++)
                    if (survives(was.fx[k].type))
                        want.fx[k] = was.fx[k];
            }
            if (t == track && i == a.firstStep)
            {
                want.note = Sequencer::STEP_NOTE_DEFAULT;
                want.instrument = instrument;
                want.volume = Sequencer::STEP_VELO_DEFAULT;
            }
            changed += memcmp(&want, &now.track[t].step[i], sizeof(want)) != 0;
        }
    }
    return changed;
}

bool unfreezeBeside(Pattern& to, const Pattern& from, const Pattern& before, const Area& a, int noteTrack, int noteStep, int sampleTracks, int allTracks)
{
    clear(to.track[noteTrack].step[noteStep]);
    uint32_t taken = 0;
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
    {
        bool any = false, samples = false;
        for (int i = a.firstStep; i <= endOf(before, a, t); i++)
        {
            const Step& s = before.track[t].step[i];
            any |= !isEmpty(s) && !stays(s);
            samples |= hasNote(s) && isSampleInstrument(s.instrument);
        }
        if (!any)
            continue;
        int place = -1;
        for (int k = 0; k < (samples ? sampleTracks : allTracks) && place < 0; k++)
        {
            bool free = !(taken >> k & 1) && Sequencer::trackLastStep(&from, k) >= endOf(before, a, t);
            for (int i = a.firstStep; i <= a.lastStep && free; i++)
                free = isEmpty(from.track[k].step[i]) || (k == noteTrack && i == noteStep);
            if (free)
                place = k;
        }
        if (place < 0)
            return false;
        taken |= 1u << place;
        for (int i = a.firstStep; i <= endOf(before, a, t); i++)
            if (!stays(before.track[t].step[i]))
                to.track[place].step[i] = before.track[t].step[i];
    }
    return true;
}

int freezeVolume(float behind, float room, float& gain)
{
    int v = 1;
    while (v < 100 && ampLogValues[v] * behind < room * 0.9999f)
        v++;
    gain = behind > 0.0f ? 1.0f / (ampLogValues[v] * behind) : 0.0f;
    return v;
}
} // namespace PatternTools

#endif // TW_PATTERN_TOOLS
