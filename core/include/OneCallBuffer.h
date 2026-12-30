#ifndef ONE_CALL_BUFFER_H_
#define ONE_CALL_BUFFER_H_

#include <cstdint>

// Twisted: 48 KB of external RAM shared by work that starts and ends inside one call from the main loop and needs nothing of it
// afterwards. Users: the CRAFTY wavetable reader, Capture, the zoomed waveform, the theme file, the lists of
// effects, themes and fonts (SubfolderList). A user must not call another
// one, yield to the main loop or run in an interrupt, and must write what it reads: the last user's data is still there.
constexpr uint32_t kOneCallBufferBytes = 48 * 1024;
extern uint8_t oneCallBuffer[kOneCallBufferBytes];

#endif
