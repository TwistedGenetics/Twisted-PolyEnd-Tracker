#pragma once
// Twisted (TG-114): everything in a patch that moves something else, as one list: "LFO 1 > Cutoff" and how much. It reads the
// names that the synths give their parameters; nothing is guessed: what a synth doesn't say is shown by its own name.
// Nothing here changes a patch.
#include "PolySynth/Patch.h"

#include <cstdio>
#include <cstring>
#include <strings.h>

namespace twisted_routes
{
struct Route
{
    int param;     // how much
    char text[24]; // from > to
};
inline constexpr int kMost = 16;

inline bool endsWith(const char* text, const char* end)
{
    const size_t n = strlen(text), e = strlen(end);
    return n > e && strcasecmp(text + n - e, end) == 0;
}

inline std::string valueOf(const polysynth::Patch& patch, int id)
{
    const auto& p = patch.getMetadata().params[id];
    const auto v = patch.getParamValue(id).value_or(p.defaultValue.value_or(0));
    if (p.valueFormatter)
        return p.valueFormatter(patch, v);
    char text[12];
    snprintf(text, sizeof(text), "%d", static_cast<int>(v));
    return text;
}

// false: this parameter moves nothing else
inline bool routeOf(const polysynth::Patch& patch, const polysynth::Patch::Metadata::EditorLayout::EditorSection& section, int id, Route& to)
{
    const auto& params = patch.getMetadata().params;
    if (id < 0 || id >= static_cast<int>(params.size()))
        return false;
    const char* const name = params[id].displayName.c_str();
    const bool filter = strncasecmp(section.name.c_str(), "Filter", 6) == 0;
    const char* const place = filter ? "Cutoff" : section.name.c_str();
    const auto is = [name](const char* a) { return strcasecmp(name, a) == 0; };
    const auto say = [&](const char* from, const char* what)
    {
        char own[24]; // CRAFTY: "PRESET (CUTOFF)" while it is the preset's own
        if (strncasecmp(what, "PRESET (", 8) == 0)
        {
            snprintf(own, sizeof(own), "%s", what + 8);
            if (char* const end = strrchr(own, ')'); end != nullptr)
                *end = 0;
            what = own;
        }
        to.param = id;
        snprintf(to.text, sizeof(to.text), "%.10s > %s", from, what);
        return true;
    };
    const auto find = [&](const char* wanted, int length, const char* end) // in the same section
    {
        for (const auto& e : section.elements)
            if (e.id >= 0 && e.id < static_cast<int>(params.size()))
                if (const char* n = params[e.id].displayName.c_str(); strncasecmp(n, wanted, length) == 0 && strcasecmp(n + length, end) == 0)
                    return e.id;
        return -1;
    };
    if (strncasecmp(name, "Amt ", 4) == 0) // a slot: Src 1, Dest 1, Amt 1
    {
        const int from = find("Src ", 4, name + 4), what = find("Dest ", 5, name + 4);
        return from >= 0 && what >= 0 && say(valueOf(patch, from).c_str(), valueOf(patch, what).c_str());
    }
    if (endsWith(name, " Depth")) // CRAFTY: LFO 1 DEST, LFO 1 DEPTH
    {
        const int length = static_cast<int>(strlen(name)) - 5;
        if (const int what = find(name, length, "Dest"); what >= 0)
        {
            char from[16];
            snprintf(from, sizeof(from), "%.*s", length - 1, name);
            return say(from, valueOf(patch, what).c_str());
        }
        if (is("LFO Pitch Depth") || is("LFO Amp Depth"))
            return say("LFO", is("LFO Amp Depth") ? "Amp" : "Pitch");
        if (is("Vibrato Depth"))
            return say("Vibrato", "Pitch");
    }
    if (const char* arrow = strstr(name, " > "))
    {
        to.param = id;
        snprintf(to.text, sizeof(to.text), "%s", name);
        return arrow > name;
    }
    char what[20];
    if (endsWith(name, " LFO") || endsWith(name, " Env"))
    {
        snprintf(what, sizeof(what), "%.*s", static_cast<int>(strlen(name)) - 4, name);
        return say(name + strlen(name) - 3, what);
    }
    if (endsWith(name, " Velocity"))
    {
        snprintf(what, sizeof(what), "%.*s", static_cast<int>(strlen(name)) - 9, name);
        return say("Velocity", what);
    }
    if (is("Filt EG") || is("Amp EG")) // CRAFTY
        return say(name, filter ? "Cutoff" : "Volume");
    if (is("LFO Amt") || is("LFO Amount"))
        return say("LFO", place);
    if (is("Env Amt") || is("Env Amount"))
        return say("Env", place);
    if (is("Filter Env Amount") || is("Filter Env Amt"))
        return say("Env", "Cutoff");
    if (is("Note Track") || is("Key Track"))
        return say("Key", place);
    if (is("PWM") || is("PWM Depth") || is("Velocity"))
    {
        to.param = id;
        snprintf(to.text, sizeof(to.text), "%s", name);
        return true;
    }
    return false;
}

// All of them in the order of the synth's own pages. Returns how many there are
inline int list(const polysynth::Patch& patch, Route* to, int most)
{
    int n = 0;
    for (const auto& section : patch.getMetadata().layoutFlat.sections)
        for (const auto& e : section.elements)
            if (e.type == polysynth::Patch::Metadata::EditorLayout::EditorElement::Type::kParam && n < most)
                n += routeOf(patch, section, e.id, to[n]);
    return n;
}
} // namespace twisted_routes
