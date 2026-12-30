#include "PatternTools.h"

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
                    const int slot = addFx(d, Fx::FX_TYPE_ROLL, (uint8_t)(Fx::ROLL_PERIOD_1_2 + rate));
                    Step* next = i < end ? &to.track[t].step[i + 1] : nullptr;
                    if (slot >= 0 && next && next->note == Sequencer::STEP_NOTE_EMPTY && !next->hasAnyFx())
                        next->fx[slot] = { (uint8_t)Fx::FX_TYPE_OFF, 0 };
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
} // namespace PatternTools

#endif // TW_PATTERN_TOOLS
