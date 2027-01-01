# v1.25.0: engineering checkpoint (1 Jan 2027)
**State: in development, for ChatGPT's review. No GitHub build, not published, not merged. Nothing here has run on a Tracker.** Instruction: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_v1.25.0.md. v1.24.0 `2ab5e127` and its built package are unchanged.

## 1. Completed (computer-tested)
| Area | IDs | What |
|---|---|---|
| Project Archive | TG-170, 171, 172, 175 | Back up after saving, timed backup, history and size, Delete Older by hand, "on this card". Off by default; only while nothing plays; no memory of their own |
| Patterns | TG-078, 086, 087, 092 | Conditions (the sequencer's own Chance, older firmware plays it), eight snapshots with the project, eight clips for all projects, repeat counts as slots in a row |
| Breaks | TG-029, 047 | Render & Slice, Break Enhancer |
| Synths | TG-103, 107, 108 | With Shift in the patch editor: Mutate for every synth, previous and next preset, A/B |
| Sampling | TG-001, 002, 056 | Places (favourite folders, last used samples), Wavetable Morph between two files |
| Plugins (own branch) | CE-009 | **Memory protection:** a plugin can write only into its own memory and the stack |
| Found already published | TG-033, 096 | Loop BPM and Fit Bars; named song sections |

Still partial: TG-013 (an instrument holds 48 markers, so 64 divisions need a new format), TG-088 (20 undo steps, now with the snapshots), TG-164 (banks and voices), TG-166. TG-176: study done, practical (docs/tasks/zip-archive-study.md). Not begun: TG-105, 112, 113, and the main-loop stalls TWP-068, 077.

## 2. Branches
| Branch | Commit | Stands on |
|---|---|---|
| `feature/v1.25.0` | `6d7bdf54` | `2ab5e127` |
| `feature/psyn-prototype` | `147f3b27` | `2ab5e127`; isolated |

## 3. Verification
| | `feature/v1.25.0` | `feature/psyn-prototype` |
|---|---|---|
| Mandatory suite | **61 of 61** on the final tree | 58 of 59; the one failure was a stand-in in the test itself, corrected, that test passes now |
| New tests | Snapshot and clip files (30 power cuts, full card, damage), conditions heard in the passes they name, repeat counts against a plain list, A/B on a failing card, Places (400 random histories with power cuts), two effects | Fence: 32 writes outside, 400 interrupts, all seven of Polyend's plugins the same to the bit |
| Start-up audit | passes | passes |

Not tested by any program: how the new screens look (Places, the Shift labels, Render & Slice). That needs Jamie's Tracker.

## 4. Memory, stack, CPU
| | v1.24.0 | v1.25.0 | Plugin branch |
|---|---|---|---|
| ITC (131,064) | 129,792 | 129,792 | 129,792 |
| **DTC (360,448)** | 358,544 | **358,848, 1,600 free** | 358,976, 1,472 free |
| OC (32,768) | 28,840 | 28,840 | 28,840 |
| External RAM (67,108,864) | 67,083,692 | 67,085,780, 23 KB free | 67,085,104 |

Sample memory unchanged. Stack: new functions at most 5,720 B of 6,144; the CRAFTY library as before, 7,272 B. No audio code of the sequencer or the synths changed. CPU on a Tracker: not measured. The fence costs about 175 instructions a plugin call, counted on the emulator.

## 5. Risks and limits
- **DTC is the next limit**: both branches together would leave roughly 1.2 KB.
- Snapshots and clips read 16 KB from the card for each turn of the wheel; while a song streams samples this is not measured.
- Automatic backups: the time they take and their start after playback need the Tracker.
- The fence changes the memory protection while the data cache is on. The emulator has no cache. It does not cover the stack.
- The guard is still **not a guaranteed deadline**, and waits for independent review.
- Merging both branches: plugin presets are marked by name there; `twStepPreset()` must use the same key.

## 6. Roadmap
Released 101 of 235 (43 %), computer-tested 47 more (20 %), partial 16, in development 2, decision needed 13, proposed 56.

## 7. Proposed scope of v1.25.0
Everything on `feature/v1.25.0`, plus anything Jamie finds in v1.24.0. Plugins stay out until the guard and the fence are reviewed. Before a build is asked for: version text, manual, notes, packaging rehearsal, one short checklist for the new functions only.

## 8. Decisions
1. **Jamie:** the results of v1.24.0 on the Tracker, then whether to publish it.
2. **ChatGPT:** review of guard and fence (`PluginGuard`, `PluginFence`, `PsynEngine.cpp`), so that plugins may be tried on a Tracker.
3. **Jamie and ChatGPT:** the 13 open CE items. Recommendation: CRAFTY, SUB2, REESE, JUNO and DX7 stay built in with their numbers and sound (CE-010 to 014 not needed); PHZ and other Polyend synths come as plugins (CE-015, 016); CE-002 and 005 are not taken, as they would replace our own faster code or need closed files.
