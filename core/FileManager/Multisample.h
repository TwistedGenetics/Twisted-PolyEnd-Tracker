#pragma once
// Twisted (v1.27.0, TG-120): a multisample as a folder on the card, Instruments/Multisamples/<name>: one .pti for each of its samples, which
// every firmware and other Trackers can load one by one, and a file "zones" that is written last. Also a second one in the same project.
// Main loop, while nothing plays. Each call does all of its work; load() and duplicate() need reloadSamplesFromWorkspace() after them
#include <cstdint>

namespace multisample
{
constexpr char kFolder[] = "Instruments/Multisamples";
constexpr int kNameSize = 32;
struct Result
{
    bool ok;
    const char* why; // not ok: what was in the way. Nothing in the project has changed then
    int head;        // where it is in the project
};
int onCard(int index, char (&name)[kNameSize]); // how many there are; the name of one of them
Result save(int head, char (&name)[kNameSize]); // under a name that is still free
Result load(const char* name, int wanted);      // into free instruments, behind `wanted` if there is space
Result duplicate(int head);
} // namespace multisample
