# Review package, 1 January 2027, night
For ChatGPT's independent review, as section 9 of docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_review_and_next_phase.md asks. Everything here is **tested on the computer only**, unless it says Tracker. Nothing was built on GitHub, published or merged.

## 1. Branches and commits
| Stream | Branch | Commit | Mandatory suite |
|---|---|---|---|
| Waits for Jamie's test | `release/1.25.0` | `b687f922` | 62 of 62 and 14 of 14, GitHub run 53178505083. Unchanged |
| **A, B: v1.26.0 with 64 slices** | `feature/v1.26.0` | `@@COMMIT@@` | **@@SUITE@@** on this commit |
| B alone | `feature/slices-64` | `2f66956f` | part of the commit above |
| **C: plugin test firmware** | `diag/plugins` | `0fa3f3e4` | **64 of 64**; and all seven of Polyend's plugins, 0 failed |

Order of integration: v1.25.0 → `feature/slices-64` → `feature/v1.26.0`. `diag/plugins` stands on v1.25.0, apart; nothing of it is in v1.26.0.

## 2. 64 slices: the faults of the review
| Point | Now | Shown by |
|---|---|---|
| Failed writes | The instrument is not saved without its slices. "Slices 49 to 64 not saved"; it stays changed, in memory, and is tried again. Save Project stops and says so | `test_more_slices.py`: 400 random histories, a refusing card |
| Missing or damaged | Four answers: none, whole, damaged, unreadable. An instrument with more than 48 carries a mark, so a file that is gone is noticed | every single bit damaged |
| Silent loss | Each loss has a message with the instrument and the reason. The damaged file is kept as `twistedSlices.bad` | same |
| Replaced instruments | Slices of the old one never come back on the new one | same |
| Power cuts | Old or new, never a mixture; exports too | 860 cuts |
| Backup, archive, Check Project | Include them, and report a missing or damaged file | archive test, FAT32 and exFAT |
| The checks themselves | Four faults put in on purpose: each was found | |

The mark is one letter in a spare byte of the instrument file (as the existing stereo mark). Older and Polyend's firmware ignore it. Instruments with up to 48 slices are written exactly as before.

## 3. Plugins: the faults of the review
| Point | Now |
|---|---|
| Diagnostic writes | All ten go into bands kept for them in the shared work memory: 32 KB below, 64 KB, 16 KB above. No live variable, stack or device is a target |
| A failed check | The first one ends the self-test. If the protection does nothing at all, the ten writes change only the kept bands; tested with a protection that does nothing |
| Wrong protection or stacks | Before a plugin runs, the settings of the memory protection are read back from the processor and compared; the room must hold both stacks. Otherwise no plugin runs, and a message says so. Seven wrong settings tested |
| Watchdog | By the manual's steps: unlocking, limited waits, read back. It is on before the first plugin instruction, and if it does not take its settings no plugin runs. Modelled: ten minutes of music, on and off, a stopped interrupt |
| Boot loops, start | As at the last checkpoint: a mark on the card before each load; a plugin that stopped the last start is left out |
| Sample memory without plugins, names and versions in projects and archives | Unchanged, tests passed |

**What only a Tracker can show:** the data cache when the protection changes, the real watchdog, real processor load. For the watchdog there is now a **proof without any plugin**: with the word `watchdog` in `System/PluginTest.txt` the firmware notes that it begins, switches its interrupts off and stands still; the next start writes `/PluginWatchdog.txt` with the reason for the reset. Do this step first. If it fails, no plugin test follows.
It remains a guard, not a guarantee of audio deadlines: a hang inside our own code, or one call that overruns, is not covered.

## 4. New in v1.26.0 since the last checkpoint
| ID | What | Where |
|---|---|---|
| TG-078 | Conditions: first time, not the first, turn 1/3 to 8/8, as or unlike the track to the left | effect C |
| TG-099 | Eight Performance scenes: all 12 effects and the tracks at once | Performance, Shift + pads 1 to 8; with Rec on they store |
| TG-110 | Snapshots bring mixer, macros of the three synths, or both; with fade | Master, Shift + EQ, Brings |
| **TG-109** | **Continuous morph between presets** of CRAFTY, SUB, SUB2, JUNO and REESE. The review was right: it was needed in all five, as their knobs count from the preset. CRAFTY: a modulation whose target changes is at nothing at that moment | Edit Patch, Shift + Save As |
| TG-115 | The envelope picture showed the offset from the preset; now it shows the value that is heard | Edit Patch |
| TG-116 | Filter picture: low, band, high pass, cutoff, peak | Cutoff, Resonance, CRAFTY Morph |
| TG-040 | Variable Rate: a sampling rate that moves, with filters that follow | Sample Editor effect |
| TG-013 | 64 slices, merged | |

Before: ducking, snapshots, section export, morph, envelope picture, 4.5 KB of DTC.

## 5. Memory and processor
| | ITC of 131,064 | DTC of 360,448 | OC of 32,768 | External RAM free |
|---|---|---|---|---|
| v1.25.0 | 129,792 | 359,020 | 28,840 | 23 KB |
| **v1.26.0** | **130,408** | 354,656 | 30,376 | **8.9 KB** |
| Plugin test | 129,792 | 359,704 | 28,840 | 20 KB |

- **External RAM and ITC (656 B) are the next limits.** Further features need room first. Sample memory was not touched.
- Stack: no function deeper than before. Start-up check passes. No new call from fast memory into flash. Tracker Mini builds.
- **No processor load is measured.** v1.26.0 adds work in the audio interrupt only when ducking is on.

## 6. Known limits
- **Conditions** use new numbers of the Chance effect. Older and Polyend's firmware play such a note every time; nothing else changes in the pattern file.
- **Morph:** lists (waves, filter type, wavetable files) and DX7 voices still change over in the middle. Between algorithms there is nothing in between.
- **Scenes** hold the chosen row, not its number, and no patterns.
- Shift + pads 1 to 8 in Performance did the same as without Shift before; that is given up.
- 64 slices: 48 pads at a time. Streamed samples with many slices must be heard on a Tracker.
- Drawing an envelope by hand (rest of TG-115) is not there.

## 7. Studied, not built
**Master EQ (TG-121).** The Tracker has a five-band EQ already, in its audio chip: no processor time, but **not in exports**. One in software costs about 1,500 instructions a band, side and block: five bands in stereo about 15,000 of 2.1 million cycles, **about 1 %**. About 400 B of ITC. Possible. It should be off by default.
**EQ for each part (TG-122).** Three bands on all eleven parts in stereo: about 100,000 to 150,000 instructions a block, **5 to 7 %**; parts without EQ cost nothing. Possible only after a processor measurement, and ITC has to be freed first. My proposal: master first.
**Freeze and dry bounce (TG-119, 135).** Render & Load in Render Selection (stock) already bounces a selection into a new instrument, but through the master effects, so they would be heard twice. Design: render the sum of the part outputs before the master, load it, put one note in place of the selection, keep the original for Undo. To settle first: equal level on replay, and the tail of the last note. Next on the list.

## 8. Proposed v1.26.0
Everything in section 4 and "before". Then freeze and bounce if its level test passes. Not in: plugins, EQ.

## 9. Hardware checks, in three sittings
**A. v1.25.0 (now):** the 12 checks of docs/tasks/release-1.25.0-checklist.md.
**B. v1.26.0 (after its build), 9 checks:** 1 a busy project, `/TwistedPerf.txt`. 2 Ducking at 170 BPM. 3 a snapshot with All and a fade of 16 steps at the pattern's end. 4 two Performance scenes while it plays. 5 `4/4` and `TrL` conditions. 6 morph between two CRAFTY presets, then two of SUB2: any jump? 7 an instrument with 64 slices: play, save, restart, play slice 60. 8 open the same project in the old firmware and back. 9 export one section.
**C. Plugins (after review and a separate yes), second card only:** 1 the watchdog proof alone. 2 the self-test without a plugin. 3 one plugin, `/PluginTest.txt`. Stop at the first failure.

## 10. Decisions
- **ChatGPT:** review `0fa3f3e4` (`PluginCheck`, `PluginFence::fenceReads`, `WatchdogSteps.h`, `TimeControl.cpp`) and `@@COMMIT@@`. Is the use of new Chance numbers accepted as it is (section 6)?
- **Jamie, when you like:** the 12 checks of v1.25.0. Later: one build of v1.26.0, and after the review one of the plugin test firmware.
