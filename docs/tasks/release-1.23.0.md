# Release 1.23.0: package for independent review (31 Dec 2026)
**State: v1.23.0 failed on the Tracker (TWP-086) and was never published. Its contents came out as v1.23.1, 12 of 12 steps, 31 Dec: twp-086-start-freeze.md.** Tracker+ only. What follows is the record from before.

## The build to test: run 52896063492, `29d76f2c`, 31 Dec
| Step | Result |
|---|---|
| Mandatory tests | **52 of 52** |
| Release checks | **14 of 14** |
| Memory | ITC 129,792, DTC 358,444, OC 28,840, external RAM 67,076,708 B: as reviewed |
| Against v1.22.0's published image | No new call from fast RAM into flash; deepest stack chain 7,264 B (was 7,272) |
| Firmware | `TrackerPlus_Twisted_1.23.0.ptf`, SHA-256 `ec247366129d11dd3ee40c13b826e20e2fe2da8390b9363bf7238853eab0052b` |
| SD card files | `Twisted_1.23.0_SD_Card.zip`, SHA-256 `b110f98a92e920915fe87e103dad34335615409caab3fc706cd2612e75f0a921` |

Package: https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker/actions/runs/52896063492/artifacts/18303935648 (kept until 31 March 2027).
Optional measuring images: https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker/actions/runs/52896063492/artifacts/18304340258 (`MEASURE_29d76f2` is 1.23.0, SHA-256 `dcdc5114…`; `MEASURE_33a6eb6` is 1.22.0, `0930f74a…`).
Neither can be downloaded in Claude's session; figures and hashes are from the build's log.

## First build, 31 Dec: run 52890045417, `88639317`: failed, no firmware package
| Step | Result |
|---|---|
| Three compiles, start-up gate | Passed |
| Memory on GitHub | ITC 129,792, DTC 358,444, OC 28,840, external RAM 67,076,708 B: **as reviewed** (DTC the expected 4 B more) |
| Mandatory tests | 51 of 52. The impulse response test could not start: `No module named 'numpy'` |
| Release files, measuring images | Not made: the run stops at a failed test |

**Cause, Claude's mistake:** numpy was installed in the step that fetches the compiler. GitHub skips that step when the compiler is in its cache, as it was. **The firmware is not concerned.**
**Repair:** `fix/release-1.23.0-numpy` `29d76f2c`, one commit on `88639317`, only `.github/workflows/build.yml`: numpy is installed in a step that always runs.
**Checked for the second build:** the failed test passes with GitHub's versions (Python 3.10, numpy 1.21.5), also with other processor types; the whole packaging step with that Python: 14 of 14 checks passed.
Approved by Jamie, 31 Dec, 03:43; used for the build above.

| | |
|---|---|
| Branch | `release/1.23.0` `29d76f2c` |
| Firmware source | `5c9e5cad` (`feature/milestone-9`). On top only version number, texts, manual, release tools, workflow |
| Built on | v1.22.0 `33a6eb68`, which Jamie tested 10 of 10 |

## Contents
| Part | Record |
|---|---|
| Two-pane File Manager, System folder migration, groove of a break | milestone-3.md |
| Pattern Tools, track lengths, section copy and move, Break Lab memory | milestone-4.md |
| Viewer, number of tracks, mono samples on one voice | milestone-5.md, milestone-6.md |
| Faster display (CE-001, version C), external RAM recovered, subfolders | display-ce-001.md, milestone-7.md |
| Groove, Cut Up, Ghost Notes, Morph, 11 effects | milestone-8.md |
| 2,048 CRAFTY presets, wavetable browser, single slices in Break Lab, 53 impulse responses, Long Reverb | milestone-9.md |
| **New since Milestone 9:** Akaizer correction (TWP-085, below); favourites in every synth's Preset list, with SHIFT + Insert the wheel stops only at them (TG-156 complete for all built-in synths); DX7 banks in subfolders (CE-029) | here |

**Left out:** the `.psyn` plugin host (its freeze guard waits for your review), patch folders of the stock synths, CE-032.

## TWP-085: the Sample Editor's Akaizer. Cause found, corrected
Compared with the approved live engine and Paula's CHOPPAGE, same samples and settings, 14,516 settings.
1. **Left and right swapped from grain to grain.** The original algorithm counts in interleaved values. With a stereo sample its input and output steps can differ by an odd number; every other grain then reads right into left. About half of all settings, among them 150, 175, 200 and 300 % at cycle 800. A tone only on the left came out on the right at full level (0 dB); in the live engine, CHOPPAGE and now here it is 73 to 79 dB down.
2. **Half-rate imports got grains twice as long in time**, and their tempo was worked out for the full rate.

Not the cause: gain, clipping, summing of grains, interpolation, compiler, or the algorithm for one channel.
**Correction** (`fix/akaizer-stereo` `092730b3`): each side is stretched by itself with the unchanged core, as live and CHOPPAGE do. At every tested setting without pitch it equals the live engine to 53 dB or better, at the same level. With pitch 24 to 26 dB, because live interpolates linearly and the editor more finely; that was so before and is left alone.
Break Lab's single slices use the same solution. **The live engine and Paula's Revenge are not changed.** All releases up to v1.22.0 have the fault; samples already stretched stay as they are.

## Checks on this commit (this computer, GitHub's compiler versions)
| Check | Result |
|---|---|
| Mandatory tests | **52 of 52**, on this exact tree, with g++ 11 as on GitHub; 3 more than Milestone 9 |
| Fast RAM (ITC) | 129,792 of 131,064 B (v1.22.0: 128,392). No new call into flash (159 functions, as v1.22.0) |
| Internal RAM (DTC) | 358,440 of 360,448 B: **2,008 B free, the next limit** (v1.22.0: 356,524 with the same compiler) |
| OC RAM | 28,840 of 32,768 B |
| External RAM | 32 KB free (v1.22.0: 16 KB) |
| Sample memory | Unchanged |
| Stack | 7,264 B, 8 B less than v1.22.0; within the exception for CRAFTY's library |
| Start-up audit (IR-013) | Pass |
| Tracker Mini | Builds (DTC 1,768 B free); no file is released |
| Measuring images | Both fit: ITC 130,472 B (this source), 129,072 B (v1.22.0) |
| Release tools | Their own tests pass. The whole packaging step on the local build: **14 of 14 checks passed**, against the real files of v1.22.0. Two downloads were replaced by a stand-in here, as this session may not reach that server; they run for the first time on GitHub |

## Please review
1. **Milestones 3 and 4.** Neither has your acceptance on record. They hold what touches Jamie's files (file manager, migration) and the sequencer.
2. **TWP-085**, as it changes the sound of an existing effect, at Jamie's request.
3. **The release tools**, changed because this is a new source:
   - They compare with the published v1.22.0 (its firmware hash is checked) instead of the image behind v1.21.0.
   - **DTC is accepted from 358,440 to 358,456 B, not to the byte.** GitHub's compiler package takes 4 B more than the local one; that cost v1.22.0 a build. ITC, OC and external RAM stay exact.
   - The check of the card's contents still expected 10 preset banks; it now expects 23, and the 53 impulse responses. It would have failed the build.
4. **The new option `measure_too`:** in the same run, after the release files are finished, it builds two measuring images: this source and v1.22.0's, both with the performance log. They never enter the release.

Publishing and moving `main` get their own approval after Jamie's test.

## Not known until it runs on a Tracker
CPU load, the display's real speed, SD card behaviour during large copies while a sample streams, how long stretching and Long Reverb take, the feel of the wheel, and how the new presets and effects sound. No CPU saving is claimed.

---
# Jamie's check: 12 steps, once
Copy the whole SD card to the computer first. Accepted things (CRAFTY, SUB2 and so on) are not repeated. If a step fails, note its number and send `/TwistedCrash.txt` if there is one.

| | Do | Right when |
|---|---|---|
| 1 | Unpack both zips onto the card (**Merge**), install, restart | Config > Firmware shows **1.23.0** |
| 2 | Play a busy project for 3 minutes. Scroll, change screens, turn the mixer | It sounds as before. No glitches, no wrong or leftover text on the screen |
| 3 | **File Manager:** new folder; copy a folder of samples into it; rename one; delete the copy; look at a text and a JPEG | Everything is where it should be |
| 4 | **System Folder** (Shift + 8), Yes. Restart. Load a patch and an effect | Your patches, themes and effects are there |
| 5 | **Sample Editor, Akaizer:** a stereo break at 150 % and 200 % | Same sound as the Akaizer play mode |
| 6 | **Break Lab:** stretch one slice, pitch another, Keep Time on, Play Slice, Save New. Save the project, open Break Lab again | The slices sound as set, and the settings are back |
| 7 | **Pattern Tools** while it plays: Groove, Cut Up, Ghost Notes, Morph. Revert one, Keep one, Undo | You hear the change; Revert and Undo bring it back |
| 8 | **Track Length** 12 on a hi-hat track of a 16-step pattern. Save, restart | It runs against the others, also after the restart |
| 9 | **Max tracks** 8, then 16 again. Copy a song section | The hidden tracks come back unchanged |
| 10 | **CRAFTY:** load three presets from banks 11 to 23. Turn quickly through a bank | One click, one preset; it loads when you stop |
| 11 | **Favourites:** Insert on a wavetable, a SUB2 preset and a DX7 voice. Restart. SHIFT + Insert in the SUB2 list | The `*` are still there; the wheel stops only at them |
| 12 | One new effect (Reese Builder or Drum Bus), then **Long Reverb** with a hall | They finish and sound right |

---
# Optional and separate: measuring
Not part of the acceptance.

**Optional, for the figures** (two more installations; the numbers for mono samples and the display come only from here): install each file from `twisted-measure-1.23.0`. On each: project M (8 tracks of mono samples, no synths), 2 minutes; then a busy project with a streamed sample, 3 minutes, scrolling now and then. After each, send `/TwistedPerf.txt`, then delete it from the card. Finish by installing 1.23.0 again. If you moved to the System folder in step 4, press **Old Folders** before the v1.22.0 image.
