// host stand-ins for the firmware pieces the CRAFTY voice refers to
#include <cstdint>
#include "Tracker.h"
Tracker* Tracker::getInstance() { return nullptr; }
extern "C" void twCrashCrumb(uint32_t) {}

#if __has_include("OneCallBuffer.h")
#include "OneCallBuffer.h"
alignas(32) uint8_t oneCallBuffer[kOneCallBufferBytes];
#endif
