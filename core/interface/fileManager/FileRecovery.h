#pragma once
// Twisted (CE-026 to 030): what the file manager does survives a power cut. Before a step that could leave a file or folder
// without its proper name, that step is written to a small file on the card (kJournal). At the next start recover() reads it
// and puts the card back to where the step had not begun, or finishes it if everything is in place already.
#include "Platform.h"
#include "config.h"

namespace FileRecovery
{
// Names in capitals with 8 + 3 letters take one directory entry, so they appear and disappear in one go
inline constexpr char kPartName[] = "~COPYING.TMP"; // the unfinished new one, beside its target
inline constexpr char kOldName[] = "~REPLACE.TMP";  // the one that is replaced or deleted
inline constexpr char kJournal[] = "TWFILEOP.TMP";

enum class Step : uint8_t
{
    kNone,
    kCopy,  // kPartName beside the target, then takes its place
    kMove,  // from "source" to the target
    kDelete // a folder: the target is called kOldName first, then deleted
};

// false: can't write on the card, don't begin the step. source: for kMove
bool begin(FileSystem* fs, Step step, const char* target, const char* source = nullptr);
void end(FileSystem* fs, bool clean = true); // the step is complete, or was undone. false: its unfinished copy could not be deleted
void finish(FileSystem* fs); // no more steps: the journal goes
// Once after the card is mounted, before anything else uses it. true: something was put right
bool recover(FileSystem* fs);

bool besideTarget(const char* target, const char* name, char* out); // out: kMaxFilePathLen + 1
// "from" (a file, or a new folder) takes the target's place; the one that is there now goes only when that is done. After begin()
bool takePlace(FileSystem* fs, const char* from, const char* target);
// All of it or nothing: for a small file that is rewritten
bool replaceFile(FileSystem* fs, const char* path, const void* data, size_t bytes);
} // namespace FileRecovery
