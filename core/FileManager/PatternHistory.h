#pragma once
// Twisted (TG-088): Undo and Redo of patterns in the memory that held 20 whole ones. Of each step only the bytes that are not as
// in an empty one are kept: a note and its instrument take three. Most patterns take one or two KB, so 100 to 300 of them fit,
// and even one with every byte of every step in use fits 15 times.
//
// Undo grows from the front of the memory, Redo from its end. When there is no room, the oldest go. Main loop only.
#include <algorithm>
#include <cstdint>
#include <cstring>

// Pattern: as Sequencer::strPattern. Note: what goes with one (its number, the selection)
template <class Pattern, class Note, uint32_t kBytes>
class PatternHistory
{
    using Step = typename std::remove_reference_t<decltype(Pattern::track[0].step[0])>;
    static constexpr int kTracks = sizeof(Pattern::track) / sizeof(Pattern::track[0]);
    static constexpr int kSteps = sizeof(Pattern::track[0].step) / sizeof(Step);
    static constexpr uint32_t kHead = offsetof(Pattern, track), kMap = (kSteps + 7) / 8;
    struct Ends // before and after each
    {
        uint32_t size; // of all of it
    };

  public:
    static constexpr uint32_t kMost = 2 * sizeof(Ends) + sizeof(Note) + sizeof(Pattern) + kTracks * (kMap + kSteps);
    static_assert(kBytes >= 3 * kMost && sizeof(Step) == 8);

    void clear() { front = back = undos = redos = 0; }
    int undoCount() const { return undos; }
    int redoCount() const { return redos; }

    // The pattern before a change
    void store(const Pattern& p, const Note& note)
    {
        back = redos = 0;
        makeRoom();
        front += pack(memory + front, p, note);
        undos++;
    }
    void drop() // the last one stored
    {
        if (undos == 0)
            return;
        front -= sizeBefore(front);
        undos--;
    }
    bool last(Pattern& to) const
    {
        if (undos == 0)
            return false;
        Note note;
        unpack(memory + front - sizeBefore(front), to, note);
        return true;
    }
    // now: the pattern as it is; then: takes its place. Both may be used for nothing else meanwhile
    bool undo(const Pattern& now, const Note& nowNote, Pattern& then, Note& thenNote)
    {
        if (undos == 0)
            return false;
        makeRoom(1);
        const uint32_t size = sizeBefore(front), n = pack(memory + front, now, nowNote); // between the two for a moment
        unpack(memory + front - size, then, thenNote);
        front -= size;
        undos--;
        memmove(memory + kBytes - back - n, memory + front + size, n);
        back += n;
        redos++;
        return true;
    }
    bool redo(const Pattern& now, const Note& nowNote, Pattern& then, Note& thenNote)
    {
        if (redos == 0)
            return false;
        makeRoom();
        const uint32_t n = pack(memory + front, now, nowNote);
        const uint8_t* const from = memory + kBytes - back;
        Ends e;
        memcpy(&e, from, sizeof(e));
        unpack(from, then, thenNote);
        back -= e.size;
        redos--;
        front += n;
        undos++;
        return true;
    }

  private:
    uint8_t memory[kBytes];
    uint32_t front = 0, back = 0; // used from each end
    int undos = 0, redos = 0;

    uint32_t sizeBefore(uint32_t end) const
    {
        Ends e;
        memcpy(&e, memory + end - sizeof(e), sizeof(e));
        return e.size;
    }
    // for one more of any size. keep: so many of the last Undos stay
    void makeRoom(int keep = 0)
    {
        if (kBytes - front - back >= kMost)
            return;
        uint32_t go = 0;
        while (undos > keep && kBytes - front - back + go < 3 * kMost) // some more than needed: this moves them all
        {
            Ends e;
            memcpy(&e, memory + go, sizeof(e));
            go += e.size;
            undos--;
        }
        memmove(memory, memory + go, front - go);
        front -= go;
        while (redos > 0 && kBytes - front - back < kMost) // the furthest: the last in memory
        {
            const uint32_t size = sizeBefore(kBytes);
            memmove(memory + kBytes - back + size, memory + kBytes - back, back - size);
            back -= size;
            redos--;
        }
    }

    static uint32_t pack(uint8_t* to, const Pattern& p, const Note& note)
    {
        uint8_t* at = to + sizeof(Ends);
        const auto add = [&at](const void* from, size_t n)
        {
            memcpy(at, from, n);
            at += n;
        };
        add(&note, sizeof(note));
        add(&p, kHead);
        add(reinterpret_cast<const uint8_t*>(&p) + kHead + sizeof(p.track), sizeof(p) - kHead - sizeof(p.track));
        for (const auto& track : p.track)
        {
            add(&track.length, sizeof(track.length));
            uint8_t* const map = at;
            memset(map, 0, kMap);
            at += kMap;
            for (int s = 0; s < kSteps; s++)
            {
                uint64_t step;
                memcpy(&step, &track.step[s], sizeof(step));
                step ^= kNothing;
                if (step == 0)
                    continue;
                map[s / 8] |= 1 << (s % 8);
                uint8_t* const which = at++;
                *which = 0;
                for (int b = 0; b < 8; b++, step >>= 8)
                    if (const uint8_t byte = static_cast<uint8_t>(step); byte != 0)
                    {
                        *which |= 1 << b;
                        *at++ = byte;
                    }
            }
        }
        const Ends e{ static_cast<uint32_t>(at - to + sizeof(Ends)) };
        memcpy(to, &e, sizeof(e));
        memcpy(at, &e, sizeof(e));
        return e.size;
    }
    static void unpack(const uint8_t* from, Pattern& p, Note& note)
    {
        const uint8_t* at = from + sizeof(Ends);
        const auto take = [&at](void* to, size_t n)
        {
            memcpy(to, at, n);
            at += n;
        };
        take(&note, sizeof(note));
        take(&p, kHead);
        take(reinterpret_cast<uint8_t*>(&p) + kHead + sizeof(p.track), sizeof(p) - kHead - sizeof(p.track));
        for (auto& track : p.track)
        {
            take(&track.length, sizeof(track.length));
            const uint8_t* const map = at;
            at += kMap;
            for (int s = 0; s < kSteps; s++)
            {
                uint64_t step = kNothing;
                if (map[s / 8] >> (s % 8) & 1)
                {
                    const uint8_t which = *at++;
                    for (int b = 0; b < 8; b++)
                        if (which >> b & 1)
                            step ^= static_cast<uint64_t>(*at++) << (8 * b);
                }
                memcpy(&track.step[s], &step, sizeof(step));
            }
        }
    }
    static constexpr uint64_t kNothing = 0xFFFF0000000000FFull; // an empty step: note, volume and micro-move -1
};
