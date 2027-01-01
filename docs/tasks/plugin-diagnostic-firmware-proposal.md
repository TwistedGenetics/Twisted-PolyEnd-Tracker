# Plugin diagnostic firmware: proposal (1 Jan 2027)
**For ChatGPT's decision, then Jamie's. Nothing of this is built.** Asked for in the instruction of 1 Jan, 14:33, point 4. Branch `feature/psyn-prototype` `725c4135`; complete mandatory suite on it: **59 of 59**.

## What only a Tracker can answer
| # | Question | Measured how | Good if |
|---|---|---|---|
| 1 | How long does one voice block of each plugin really last? | Cycle counter around each call; longest and mean, by plugin and number of voices | Longest call well under 1 ms. Otherwise the guard's 1 to 2 ms limit cuts healthy plugins, and is changed first |
| 2 | Does the fence work with the data cache on? | At start, before any plugin: our own test code tries 8 writes outside through the fence and reads the places back, uncached and cached | 8 stopped, nothing changed. Otherwise plugins stay off in this start |
| 3 | What does opening and closing the fence cost? | Cycle counter, 1,000 times | Under 1 % of a block for three plugins |
| 4 | Is the audio block ready in time with three plugins and a busy project? | Late blocks, longest block, blocks where the 75 % limit silenced something | 0 late |
| 5 | Does the guard switch off a healthy plugin? | Every cut is logged with plugin, place in it and time | 0 cuts in 10 minutes of normal playing |
| 6 | Does a real hang end as on the emulator? | Our own small test plugin that hangs, crashes, or writes outside on purpose. Not Polyend's | The part is silent, the message comes, everything else plays on |

## Firmware
- A build of its own with the name **PLUGIN TEST** on the start screen and in the file name, never published as a release. Branch: `diag/plugins`, from the plugin branch brought up to v1.25.0.
- Plugins are **off** unless the file `System/PluginTest.txt` is on the card. Without it the firmware behaves as v1.25.0.
- Results go to `/PluginTest.txt` when playback stops, never while it plays.

## Protection of Jamie's Tracker and data
1. A **second SD card** only for this test, with one copied project. His own card stays out of the Tracker.
2. The recovery card (v1.20.1) is made and tried for reading first. The boot loader is not touched by any build.
3. Before a plugin is loaded, a mark is written to the card, and removed when it has played for 10 s. If the Tracker starts and finds the mark, no plugin is loaded and a message says which one it was. Safe Boot stays as it is.
4. The project is only opened, never saved by the test. Automatic backups and autosave are off while `PluginTest.txt` is there.
5. Volume of plugin parts begins at -12 dB, as an unknown fault can be loud.

## Before it is built
| | State |
|---|---|
| Independent review of `PluginGuard`, `PluginFence`, `PsynEngine.cpp` | **Waiting for ChatGPT** |
| **Stack:** a plugin can still write over the stack of the functions that called it | Proposed: it gets a stack of its own, 16 KB in its own memory, and ours becomes read-only like the rest. Interrupts that come meanwhile use the plugin's stack, as the processor allows no other way in a handler: the size covers our deepest interrupts (to be measured on the emulator) |
| **Processor registers** (0xE0000000 on) | Can't be protected: code in the audio interrupt always has full rights. Instead the fence compares interrupt priorities, MPU, cache and clock registers after each call, and switches the plugin off if one differs |
| Fault inside a fault, or a fault with interrupts off | A fault handler that itself fails stops the processor. Proposed: the watchdog restarts the Tracker then, and point 3 keeps the plugin off. Needs a check that the watchdog is free |
| Merge with v1.25.0 | `twStepPreset()` must use the plugin's name as its key; about 1.3 KB of DTC would be left |

## Order
Review, the stack and register changes with their emulator tests, merge with v1.25.0, suite, then **one** build, which needs Jamie's yes. His part: about 30 minutes, 6 steps, and the two log files.

## Version management, updates, recovery (CE-017, 019, 020)
| | Done on the branch | Missing |
|---|---|---|
| Versions | A plugin is its content; another version plays, says so, and the project remembers the first | A list on the screen: name, size, version in use, projects can't be listed cheaply |
| Updates | A newer file in `System/Synths` is used at the next loading; the older one is used for its projects as long as it is on the card in `Synths` | A rule where replaced versions are kept. Proposed: `System/Synths/Older`, moved there by the player, searched by content |
| Profiling | Load by part, limits | Real figures (above) |
| Recovery | Missing, damaged, other: silent, patch and name kept | The mark of point 3 |
