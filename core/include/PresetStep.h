#pragma once
// Twisted (TG-103, 107): the arithmetic of the preset buttons and of Mutate for every synth, without the instrument screen.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace twisted_preset
{
// The next one that way that may be chosen, among `count` that begin at 0; `at` itself when there is none
template <typename Usable>
int step(int at, int way, int count, Usable usable)
{
    for (int i = at + way; i >= 0 && i < count; i += way)
        if (usable(i))
            return i;
    return at;
}

// How far a knob goes, 0 to 1 over its range: four in ten move, each by at most an eighth of the range, small moves more often.
// chance and by are 0 to 1, by 1/2 is no move. It turns round at the ends, so that a knob at its end does not stay there
inline float knob(float value, float chance, float by)
{
    if (chance >= 0.4f)
        return value;
    const float r = by * 2.0f - 1.0f;
    const float move = 0.125f * r * std::fabs(r);
    const float to = value + move;
    return std::clamp(to < 0.0f || to > 1.0f ? value - move : to, 0.0f, 1.0f);
}

// A switch: one in twelve changes, to one of its places (0 to last)
inline int choice(int value, int last, float chance, float which)
{
    return chance < 1.0f / 12.0f ? std::clamp(static_cast<int>(which * static_cast<float>(last + 1)), 0, last) : value;
}

// TG-105: what kind of sound it is, by its name: the synths, the DX7 banks and your own patches keep no other note of it
enum Category : uint8_t
{
    kSubs,
    kBasses,
    kReeses,
    kLeads,
    kStabs,
    kPads,
    kKeys,
    kDrums,
    kEffects,
    kSequences,
    kOthers,
    kCategories
};
inline constexpr const char* kCategoryName[kCategories] = { "Subs and 808s", "Basses", "Reeses and hoovers", "Leads", "Stabs and plucks",
                                                            "Pads, strings, choirs", "Keys, organs, bells", "Drums", "Effects", "Sequences and arps", "Others" };

// fallback: of a synth that makes one kind of sound only
inline Category categoryOf(const char* name, Category fallback = kOthers)
{
    struct Word
    {
        const char* text; // ^: only where a word begins
        Category category;
    };
    static constexpr Word kWords[] = {
        { "reese", kReeses },   { "hoover", kReeses },   { "stab", kStabs },     { "pluck", kStabs },    { "pizz", kStabs },     { "^hit", kStabs },
        { "^chord", kStabs },   { "brass", kStabs },     { "808", kSubs },       { "sub", kSubs },       { "bass", kBasses },
        { "^bs", kBasses }, { "dread", kBasses }, { "^stb", kStabs }, { "^arp", kSequences }, { "^seq", kSequences },    { "donk", kBasses },     { "acid", kBasses },    { "growl", kBasses },   { "wobble", kBasses },  { "roller", kBasses },
        { "^neuro", kBasses },  { "303", kBasses },      { "pad", kPads },       { "string", kPads },    { "choir", kPads },     { "voice", kPads },
        { "^vox", kPads },      { "atmos", kPads },      { "ambien", kPads },    { "^strg", kPads },     { "lead", kLeads },     { "^ld ", kLeads },
        { "flute", kLeads },    { "sax", kLeads },       { "trumpet", kLeads },  { "^horn", kLeads },    { "oboe", kLeads },     { "clarinet", kLeads },
        { "piano", kKeys },     { "^key", kKeys },       { "organ", kKeys },     { "^bell", kKeys },     { "bells", kKeys },     { "clav", kKeys },
        { "harpsi", kKeys },    { "^harp", kKeys },      { "marimba", kKeys },   { "vibe", kKeys },      { "xylo", kKeys },      { "rhodes", kKeys },
        { "^e.p", kKeys },      { "^ep ", kKeys },       { "celeste", kKeys },   { "koto", kKeys },      { "guitar", kKeys },    { "^glock", kKeys },
        { "drum", kDrums },     { "kick", kDrums },      { "snare", kDrums },    { "^hat", kDrums },     { "^perc", kDrums },    { "^tom", kDrums },
        { "cymbal", kDrums },   { "conga", kDrums },     { "timpani", kDrums },  { "cowbell", kDrums },  { "sweep", kEffects },  { "noise", kEffects },
        { "riser", kEffects },  { "^rise", kEffects },   { "^fx", kEffects },    { "siren", kEffects },  { "^zap", kEffects },   { "laser", kEffects },
        { "train", kEffects },  { "wind", kEffects },    { "drone", kEffects },
    };
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    const auto isLetter = [&](char c) { return low(c) >= 'a' && low(c) <= 'z'; };
    for (const Word& w : kWords)
    {
        const bool start = w.text[0] == '^';
        const char* const word = w.text + start;
        for (const char* at = name; *at != '\0'; at++)
        {
            int i = 0;
            while (word[i] != '\0' && low(at[i]) == word[i])
                i++;
            if (word[i] == '\0' && (!start || at == name || !isLetter(at[-1])))
                return w.category;
        }
    }
    return fallback;
}

// What the wheel and the buttons stop at: 0 all, 1 favourites, 2 and on a category
enum : uint8_t
{
    kAll,
    kFavourites,
    kFirstCategory
};
// A place of a user bank that nothing was saved in
inline bool isEmpty(const char* name)
{
    for (; *name != '\0'; name++)
        if (*name == '(' && (name[1] == 'e' || name[1] == 'E') && (name[2] == 'm' || name[2] == 'M'))
            return true;
    return false;
}
inline const char* filterText(uint8_t filter)
{
    return filter == kAll ? nullptr : filter == kFavourites ? "Only favourites" : kCategoryName[filter - kFirstCategory];
}
} // namespace twisted_preset
