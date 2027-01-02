#include "KeyZones.h"

#ifdef PLATFORM_IMX

#include "Audio.h"
#include "cr_section_macros.h"
#include "mtStructs.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace key_zones
{
namespace
{
__NOINIT(EXTERNAL_RAM) Map maps[kHeads]; // clearAll() first
constexpr Map kNone{};
} // namespace
uint32_t inUse[2] = {};

AUDIO_CORE_RAM void hand(uint8_t& instrument, int8_t& note, int level)
{
    const Map& m = maps[instrument];
    for (const Zone *z = m.zone, *const end = z + m.count; z != end; z++)
    {
        if (!z->takes(note, level))
            continue;
        if (mtProject.instrument[z->instrument].isActive != 1)
            return; // gone: the head plays instead of nothing
        const int moved = note - z->root + kHome;
        note = (int8_t)(moved < kLowest ? kLowest : moved > kHighest ? kHighest : moved);
        instrument = z->instrument;
        return;
    }
}

bool Map::valid() const
{
    if (count > kZones || spare != 0)
        return false;
    for (int i = 0; i < count; i++)
        if (!zone[i].valid())
            return false;
    return true;
}

const Map& get(int head) { return head >= 0 && isHead(head) ? maps[head] : kNone; }

void set(int head, const Map& map)
{
    if (head < 0 || head >= kHeads || !map.valid())
        return;
    AudioNoInterrupts();
    maps[head] = map;
    const uint32_t bit = 1u << (head & 31);
    inUse[head >> 5] = map.count > 0 ? inUse[head >> 5] | bit : inUse[head >> 5] & ~bit;
    AudioInterrupts();
}

void deleted(int instrument)
{
    set(instrument, kNone);
    for (int head = 0; head < kHeads; head++)
    {
        Map m = get(head);
        const int before = m.count;
        m.count = (uint8_t)(std::remove_if(m.zone, m.zone + m.count, [&](const Zone& z) { return z.instrument == instrument; }) - m.zone);
        if (m.count != before)
            set(head, m);
    }
}

void clearAll()
{
    AudioNoInterrupts();
    inUse[0] = inUse[1] = 0;
    AudioInterrupts();
    memset(static_cast<void*>(maps), 0, sizeof(maps));
}

Map build(const Source* sources, int count)
{
    Map m{};
    Source s[kZones];
    count = std::min(count, kZones);
    std::copy_n(sources, count, s);
    std::stable_sort(s, s + count, [](const Source& a, const Source& b) { return a.root < b.root; });
    int low = kLowest;
    for (int i = 0; i < count;)
    {
        int layers = 1;
        while (i + layers < count && s[i + layers].root == s[i].root)
            layers++;
        const int next = i + layers;
        const int high = next < count ? (s[i].root + s[next].root) / 2 : kHighest;
        for (int k = 0; k < layers; k++)
            m.zone[m.count++] = { (uint8_t)low, (uint8_t)high, (uint8_t)(k == 0 ? 0 : 100 * k / layers + 1), (uint8_t)(100 * (k + 1) / layers), s[i + k].root, s[i + k].instrument };
        low = high + 1;
        i = next;
    }
    return m;
}

int noteInName(const char* name)
{
    static constexpr int8_t kStep[7] = { 9, 11, 0, 2, 4, 5, 7 }; // A to G
    int found = -1;
    const size_t length = strlen(name);
    for (size_t i = 0; i < length; i++)
    {
        const char letter = (char)toupper(name[i]);
        if (letter < 'A' || letter > 'G' || (i > 0 && isalpha((unsigned char)name[i - 1])))
            continue;
        size_t at = i + 1;
        int step = kStep[letter - 'A'];
        if (name[at] == '#' || (name[at] == 's' && (isdigit((unsigned char)name[at + 1]) || name[at + 1] == '-')))
            step++, at++;
        else if (name[at] == 'b')
            step--, at++;
        if (name[at] == ' ' && name[at + 1] >= '0' && name[at + 1] <= '9' && !isdigit((unsigned char)name[at + 2]))
            at++;
        const bool below = name[at] == '-' && (name[at + 1] == '1' || name[at + 1] == '2') && !isdigit((unsigned char)name[at + 2]);
        at += below;
        if (!isdigit((unsigned char)name[at]) || isdigit((unsigned char)name[at + 1]))
            continue;
        const int octave = below ? -(name[at] - '0') : name[at] - '0';
        const int note = (octave + 1) * 12 + step;
        if (note >= kLowest && note <= kHighest)
            found = note; // the last one: "Bass E 1 - A2" is an A2
    }
    if (found >= 0)
        return found;
    for (size_t i = 0; i + 2 < length; i++) // a MIDI number of three digits on its own
        if (isdigit((unsigned char)name[i]) && isdigit((unsigned char)name[i + 1]) && isdigit((unsigned char)name[i + 2]) && !isdigit((unsigned char)name[i + 3]) &&
            (i == 0 || !isalnum((unsigned char)name[i - 1])) && !isalpha((unsigned char)name[i + 3]))
            if (const int n = atoi(name + i); n <= kHighest)
                return n;
    return -1;
}

int levelInName(const char* name)
{
    struct Word
    {
        const char* text;
        int level;
    };
    static constexpr Word kWords[] = { { "ppp", 1 }, { "pp", 2 }, { "p", 3 }, { "mp", 4 }, { "mf", 5 }, { "f", 6 }, { "ff", 7 }, { "fff", 8 },
                                       { "soft", 2 }, { "medium", 5 }, { "med", 5 }, { "hard", 7 }, { "loud", 7 } };
    for (const char* at = name; *at != '\0';)
    {
        const char* end = at;
        while (isalpha((unsigned char)*end))
            end++;
        const size_t n = (size_t)(end - at);
        if (n == 1 && (*at == 'v' || *at == 'V') && isdigit((unsigned char)*end))
            return atoi(end) + 1;
        if (n == 3 && strncasecmp(at, "vel", 3) == 0 && isdigit((unsigned char)*end))
            return atoi(end) + 1;
        for (const Word& w : kWords)
            if (n == strlen(w.text) && !isdigit((unsigned char)*end) && strncasecmp(at, w.text, n) == 0)
                return w.level;
        at = n > 0 ? end : at + 1;
    }
    return 0;
}
} // namespace key_zones
#endif
