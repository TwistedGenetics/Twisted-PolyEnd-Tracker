# v1.25.0: engineering checkpoint (1 Jan 2027)
**State: built on GitHub (run 53178505083, section 9), waiting for Jamie's hardware test. Not published, not merged. Nothing here has run on a Tracker.** Instruction: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_v1.25.0_consolidation.md. v1.24.0 `2ab5e127` and its built package are unchanged.

## 1. Completed (computer-tested)
| Area | IDs | What |
|---|---|---|
| Project Archive | TG-170, 171, 172, 175 | Back up after saving, timed backup, history and size, Delete Older by hand, "on this card". Off by default; only while nothing plays; no memory of their own |
| Patterns | TG-078, 086, 087, 092 | Conditions (the sequencer's own Chance, older firmware plays it), eight snapshots with the project, eight clips for all projects, repeat counts as slots in a row |
| Breaks | TG-029, 047 | Render & Slice, Break Enhancer |
| Synths | TG-103, 107, 108 | With Shift in the patch editor: Mutate for every synth, previous and next preset, A/B |
| Sampling | TG-001, 002, 056 | Places (favourite folders, last used samples), Wavetable Morph between two files |
| Patterns | TG-088 | Undo and Redo packed: 80 to 250 steps in the memory of 20 |
| CRAFTY | TG-181, 112, 113 | Missing wavetable: grey, "!", and a message each time the part is opened, until the file is back or another is chosen. The wave that plays and its place in the table |
| Synths | TG-105 | Kinds of presets for every synth, by name: Shift + Insert |
| Project Archive | TG-180, 176, 164 | Names for backups, which then stay. ZIP: make, verify, unpack, also other computers' ZIPs. Lost wavetables out of archives and backups |
| Effects | TG-048 | Parallel Compressor rebuilt, see 1a |
| Library | TWP-091 | Pads type in Search |
| Main loop | TWP-077 | Streamed samples are refilled during Mutate's check, bank reading, wavetable comparison and snapshot copies |
| Plugins (own branch) | CE-009 | **Memory protection:** a plugin can write only into its own memory and the stack |
| Found already published | TG-033, 096 | Loop BPM and Fit Bars; named song sections |

Still partial: TG-013 (docs/tasks/slice-limit-study.md: a decision is needed), TG-166 (plugins). TG-072 has nothing left open. TWP-068 (holds up to 3.1 ms while the closed library loads a patch) can't be changed by us.

### 1a. Parallel Compressor
A made-up 170 BPM break (kick, snare, hats, ghosts, room) at 44.1 kHz. Levels in dB. **DSP-Lab was not used: its repository is not in this workspace.** No real break was available.

| | Loudness | Crest | Ghosts against the whole | First 5 ms of hits, at the same loudness |
|---|---|---|---|---|
| Original | 0 | 13.4 | -14.3 | 0 |
| v1.24.0, first settings | -0.2 | 13.3 | -8.9 | -0.2 |
| v1.24.0, Squash 100 | +2.0 | 12.0 | -5.8 | -0.5 |
| **New, first settings** | **+3.3** | 10.6 | -6.4 | -1.2 |
| New, Squash 40 | +2.3 | 11.5 | -7.8 | -0.8 |
| New, Squash 100 | +5.1 | 9.0 | -4.7 | -1.9 |

Jamie was right: the old first settings made the break no louder. New: squeezed copy brought back up, release that follows the sound, copy held down while a hit begins, drive on the copy only, rounded above -3 dB. Its settings changed, so presets of the first version sound different.

## 2. Branches
| Branch | Commit | Stands on |
|---|---|---|
| `feature/v1.25.0` | `c6be8a50`; release branch `release/1.25.0` `b687f922` | `2ab5e127` |
| `feature/psyn-prototype` | `725c4135` | `2ab5e127`; isolated |

## 3. Verification
| | `feature/v1.25.0` | `feature/psyn-prototype` |
|---|---|---|
| Mandatory suite | **62 of 62**, twice | **59 of 59** |
| New tests | Snapshot and clip files (30 power cuts, full card, damage), conditions heard in the passes they name, repeat counts against a plain list, A/B on a failing card, Places (400 random histories with power cuts), two effects | Fence: 32 writes outside, 400 interrupts, all seven of Polyend's plugins the same to the bit |
| ZIP | 204 files: the Tracker's read by Python and unzip; Mac-like, streamed, flat, commented, big ones read by the Tracker; 13 hostile and 160 damaged ones refused or harmless; 115 power cuts; full card; the restored project sounds the same to the bit | |
| Undo | 144,000 random steps against whole copies | |
| Start-up audit | passes | passes |

Not tested by any program: how the new screens look (Places, the Shift labels, Render & Slice). That needs Jamie's Tracker.

## 4. Memory, stack, CPU
| | v1.24.0 | v1.25.0 | Plugin branch |
|---|---|---|---|
| ITC (131,064) | 129,792 | 129,792 | 129,792 |
| **DTC (360,448)** | 358,544 | **359,016, 1,432 free** | 358,976, 1,472 free |
| OC (32,768) | 28,840 | 28,840 | 28,840 |
| External RAM (67,108,864) | 67,083,692 | 67,085,620, 23 KB free | 67,085,104 |

Sample memory unchanged. Stack: new functions at most 5,720 B of 6,144; the CRAFTY library as before, 7,272 B. The File Manager has a path of 7,064 B on paper, the same as in v1.24.0: it counts printing of decimals that it never does. No audio code of the sequencer or the synths changed. CPU on a Tracker: not measured. The fence costs about 175 instructions a plugin call, counted on the emulator.

## 5. Risks and limits
- **DTC is the next limit**: both branches together would leave roughly 1.2 KB.
- How long the longest main-loop actions now hold a stream is not measured.
- Snapshots and clips read 16 KB from the card for each turn of the wheel; while a song streams samples this is not measured.
- Automatic backups: the time they take and their start after playback need the Tracker.
- The fence changes the memory protection while the data cache is on. The emulator has no cache. It does not cover the stack.
- The guard is still **not a guaranteed deadline**, and waits for independent review.
- Merging both branches: plugin presets are marked by name there; `twStepPreset()` must use the same key.

## 6. Roadmap
See docs/DEVELOPMENT_REGISTER.md.

## 7. Scope
Everything on `feature/v1.25.0`. Plugins stay out until guard and fence are reviewed (docs/tasks/plugin-diagnostic-firmware-proposal.md).

## 8. Decisions
1. **Jamie:** one GitHub build of v1.25.0, when section 9 is complete.
2. **ChatGPT:** review of guard and fence, and the diagnostic firmware proposal.
3. **ChatGPT:** 64 slices, way B (docs/tasks/slice-limit-study.md).

## 9. Before the build
- **Done:** suite 62 of 62 on the source's tree, and again (62 of 62) in a clean clone with GitHub's tools (GCC 11, Python 3.10) at `f2dcdb75`; both firmwares and the effects built there.
- Packaging at `b687f922`, which differs from it only in one number of the release check: **14 of 14**, all files made. Firmware of the rehearsal: SHA-256 `89daad619d0ed1c921f323018af6c18f5062807df6ecf083e54b7f32a59fb339`. GitHub's own file will differ, as its compiler package is another one.
- One check first failed because my memory figure came from a build that was not clean (external RAM 8 B too high). Corrected to the clean build's 67,085,620 B.
- Manual section 31, notes and guide written; the hardware list is docs/tasks/release-1.25.0-checklist.md.
- **Built: run 53178505083, 1 Jan 2027, `b687f922914d8f9782b504a50b2978f534808307`.** Approved by Jamie at 18:10 for hardware acceptance only. Read from the run's log: 62 of 62 tests, 14 of 14 release checks, no failure. ITC 129,792, DTC 359,020, OC 28,840 B, external RAM 67,085,620 B (inside the accepted figures). `TrackerPlus_Twisted_1.25.0.ptf` SHA-256 `7b983e3f166136b7ecc62ddfcba021bf8aa2b73bd1596d0caa09d9dea8ffddb6`; SD card ZIP `84a38f32a0c6099c7ded34057d7ceeca6228209f217a35a1b72c1b3e44d446ec`. Artifact `twisted-release-1.25.0`.
- **Missing: Jamie's hardware test** (release-1.25.0-checklist.md; he has it as a page to tick). Then his separate yes to publish and merge.
