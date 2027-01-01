#pragma once
// Twisted (TWP-077): streamed samples are read by the main loop, and a voice holds 371 ms. Long work in the main loop (Mutate's
// check, a big preset bank, the content of wavetables) calls this between its parts, when no file operation is under way.
// Main loop only. The host tests have no streams: there the function does not exist.
__attribute__((weak)) void twKeepStreaming();
inline void keepStreaming()
{
    if (twKeepStreaming != nullptr)
        twKeepStreaming();
}
