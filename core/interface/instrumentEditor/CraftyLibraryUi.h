#pragma once
#include <cstdint>
// Twisted (Phase 2, TWP-F02 / TWP-F03): CRAFTY's preset library in the synth Load screen, and the Mutate page
// (Edit Patch, button 3, on a CRAFTY part). Tracker+ only.
#ifndef TRACKER_MINI

// the Load screen is opening: remembers what the part plays (before the browser previews anything)
void twCraftyLibraryUpdate(uint32_t ms); // every pass of the main loop while the instrument screens are open
void twCraftyLibraryLeft(); // the instrument screens open again
void twCraftyLoadBegin();
// the Load screen is open (stock buttons set): on a CRAFTY part, button 0 opens the library.
// `patches` puts the stock patch browser back.
void twCraftyLoadExtras(void (*patches)());
// Edit Patch's button 3 on a CRAFTY part: the Mutate page. `back` puts the stock editor buttons back.
bool twCraftyOpenMutate(void (*back)());

#endif
