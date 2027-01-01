#pragma once
// Twisted (TG-013): the slices 49 to 64 of the open project's instruments on the card. An instrument file holds 48, so that
// every firmware can read it. The others are in patterns/twistedSlices, with a mark of the 48 they belong to: if older firmware
// has changed those, the others are left out. Beside an exported .pti they are in a file of the same name that ends in .slices.
#include "mtStructs.h"

namespace MoreSlices
{
void beforeSave(int instrument);      // its file is about to be written to the workspace
void saved(int instrument);           // and has been
void opened();                        // the workspace's instruments are in memory
void reloaded(int instrument);        // it was read from the workspace once more
bool exported(int instrument, const char* pti); // true: nothing to do, or done
void imported(int instrument, const char* pti); // after it was read from there
void warn(int before, int now);       // once for each step over 48
} // namespace MoreSlices
