#pragma once
// Twisted (TG-013): the slices 49 to 64 of the open project's instruments on the card. An instrument file holds 48, so that
// every firmware can read it. The others are in patterns/twistedSlices, with a mark of the 48 they belong to: if older firmware
// has changed those, the others are left out. Beside an exported .pti they are in a file of the same name that ends in .slices.
// An instrument file that has more than its 48 says so, and which (kHasMore and a check of them, in its unused name, as Stream does). So a
// companion that is missing, damaged or older is always noticed and told, never taken for "there were only 48".
#include "MoreSlicesCheck.h"
#include "mtStructs.h"

namespace MoreSlices
{
constexpr char kHasMore = 'M';
void stamp(int instrument, strInstrument& file);     // the file it is written to says that it has more, and which
bool beforeSave(int instrument);      // its file is about to be written to the workspace. false: the card refused; don't write it
void saved(int instrument);           // and has been
void opened();                        // the workspace's instruments are in memory
void reloaded(int instrument);        // it was read from the workspace once more
// An export: before its .pti takes its name, and after. Until then the earlier export of that name is whole
bool exportBegins(int instrument, const char* pti); // false: the card refused, leave the earlier one
void exported(int instrument, const char* pti);
void imported(int instrument, const char* pti); // after it was read from there
// The project's own file. Before its instruments are written it gets the new slices beside those that it had: whatever is
// there after a power cut, its slices are too. Afterwards only the new ones
// false: some can't be read, or are lost and the player has not been told yet. Then nothing of the project is replaced
bool toProject(const char* path, bool afterwards);
bool fromProject(const char* path);   // the workspace's file when a project is opened
void warn(int before, int now);       // once for each step over 48
} // namespace MoreSlices
