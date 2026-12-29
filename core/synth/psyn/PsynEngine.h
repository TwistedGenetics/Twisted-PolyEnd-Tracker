#pragma once
// Twisted (CE-009, prototype; branch feature/psyn-prototype only): one optional .psyn synth plugin for each synth part.
// The plugin's memory is taken from the end of the sample memory while it is loaded (PluginMemory.h) and is never taken
// from a sample. Call these from the main loop only, with the sequencer and the file manager idle.
#include "PsynImage.h"

#include <cstdint>
#include <memory>

namespace polysynth
{
class InstrumentTypeRegistry;
}

namespace twpsyn
{
static constexpr int kParts = 3;
static constexpr int kFirstTypeId = 200; // our own numbers: Polyend's (10 is PHZ there and CRAFTY here) are never used

struct Info
{
    char name[9];         // "PHZ"
    char title[25];       // "Phase Distortion"
    uint32_t bytes;       // everything it needs, with all its voices
    uint8_t voices;
};

// Reads and starts the plugin in the shared scratch memory, gives it all its voices, and counts. Takes no sample memory.
// Not while a sample preview or a Sample Editor plugin uses the scratch memory.
Result measure(const char* path, Info& info);

// Takes the memory and loads. On any failure nothing has changed. The part must not have the plugin's voices any more.
Result openPlugin(int part, const char* path);
void closePlugin(int part);
bool isOpen(int part);
const Info& info(int part);
bool isFrozen(int part); // it never came back from a call and was cut off (PluginGuard.h): silent until closed

void registerTypes(polysynth::InstrumentTypeRegistry& registry);

// The sample memory as the samples may use it now; SAMPLE_MEMORY_SIZE while no plugin is loaded
uint32_t sampleMemoryLimit();
// What is left for samples or plugins, in bytes
uint32_t sampleMemoryFree();
} // namespace twpsyn
