// Twisted: what the graph bench's objects reach outside the audio library, for the ARM bench only.
// Nothing here is firmware.
#include <cstdint>
#include <cstddef>
#if __has_include("TwistedPerf.h") /* not in v1.20.1 */
#include "TwistedPerf.h"
#define TW_HAS_PERF 1
#endif
#include "mtSequencer.h"
// the reverb's second buffer and the delay's lines (core/source/Tracker.cpp puts them in external RAM)
uint16_t externalRamReverbBuff[16384];
int16_t externalRamDelayBuff[3 * 262144];
#ifdef TW_HAS_PERF
TwPerfCounters twPerfCounters;
void twPerfCount(volatile uint32_t* counter) { *counter = *counter + 1u; }
#endif
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}
float Sequencer::getCurrentTempo() { return 120.0f; } // the delay's synced rate (not used by the cases)
