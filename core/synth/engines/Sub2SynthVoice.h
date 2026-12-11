#pragma once

#include "PolySynth/sdk/InstrumentType.h"
#include <memory>

namespace polysynth
{
// Twisted (Phase 2, TWP-F04): SUB2, the redesigned mono bass (see Sub2SynthVoice.cpp). Classic SUB is unchanged.
std::unique_ptr<InstrumentType> createSub2Synth();
} // namespace polysynth
