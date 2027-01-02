#pragma once
// Twisted (v1.27.0): the zones of multisample instruments on the card, patterns/twistedZones (KeyZones.h)
#include "KeyZones.h"

namespace key_zone_store
{
void load();    // of the workspace
void changed(); // written a moment later
void service(); // main loop
bool flush();   // false: the card is full or failing; they stay in memory and it is tried again
bool copy(const char* from, const char* to);
// One map in a file of its own: of a multisample on the card (Multisample.h)
bool write(const char* path, const key_zones::Map& map);
bool read(const char* path, key_zones::Map& map);
} // namespace key_zone_store
