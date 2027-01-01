#pragma once
// Twisted (TG-109, 115, 116): in CRAFTY, REESE, SUB, SUB2 and JUNO most knobs count from the preset: 0 is the preset's own value.
// What such a knob stands for is needed wherever two presets meet (Morph) and wherever a value is drawn
#include "PolySynth/config.h"

#include <algorithm>
#include <cmath>

namespace twisted_offsets
{
struct Base
{
    int value = 0, low = 0, high = 0; // the preset's own value, and the limits of preset and knob together
    int with(float knob) const { return std::clamp(value + static_cast<int>(std::lround(knob)), low, high); }
};
// false: this parameter is a value of its own, or a list
bool baseOf(polysynth::InstrumentTypeId type, int preset, int param, Base& to);

// the engines' own
bool ofCrafty(int preset, int param, Base& to);
bool ofReese(int preset, int param, Base& to);
bool ofSub(int preset, int param, Base& to);
bool ofSub2(int preset, int param, Base& to);
bool ofJuno(int preset, int param, Base& to);
} // namespace twisted_offsets
