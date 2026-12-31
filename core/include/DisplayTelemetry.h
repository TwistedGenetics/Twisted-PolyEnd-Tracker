#ifndef DISPLAY_TELEMETRY_H_
#define DISPLAY_TELEMETRY_H_

#include <cstdint>

// Twisted (CE-001): what the display code did since start-up, for the performance log
struct DisplayTelemetry
{
    uint32_t frames;          // pictures handed to the screen
    uint32_t listBytes;       // most memory the display lists took
    uint32_t listsLeftOut;    // controls that did not fit in a picture
    uint32_t commandsDropped; // commands a control sent that have no display list form
    uint32_t sendFailures;    // background transfers that failed and were sent again
};
extern DisplayTelemetry displayTelemetry;

#endif
