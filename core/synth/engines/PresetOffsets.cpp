#include "config.h"
#ifdef FEATURE_SYNTH

#include "PresetOffsets.h"

bool twisted_offsets::baseOf(polysynth::InstrumentTypeId type, int preset, int param, Base& to)
{
    switch (type)
    {
        case polysynth::InstrumentTypeId::kCraftySynth: return ofCrafty(preset, param, to);
        case polysynth::InstrumentTypeId::kReeseSynth: return ofReese(preset, param, to);
        case polysynth::InstrumentTypeId::kSubSynth: return ofSub(preset, param, to);
        case polysynth::InstrumentTypeId::kSub2Synth: return ofSub2(preset, param, to);
        case polysynth::InstrumentTypeId::kJunoSynth: return ofJuno(preset, param, to);
        default: return false;
    }
}

#endif
