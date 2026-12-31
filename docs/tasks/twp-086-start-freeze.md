# TWP-086: v1.23.0 freezes at "Opening last project..." (31 Dec 2026)
**State: repaired and confirmed on the Tracker+ (v1.23.1, 31 Dec, 19:52): 6 of 6 checks passed, no freeze in `/TwistedCrash.txt`.** v1.23.0 `29d76f2c` must not be installed again. v1.22.0 does not have this code. Not published.

## Cause
v1.23.0's new screen drawing (CE-001, version C) sends the picture by DMA. The DMA follows a list of descriptors in OC RAM.
- Our commit `82ce476b` moved them there because DTC was full, with the note that the data cache does not cover OC RAM. **That was wrong:** `board.c`, region 7, makes it write-back cached.
- `EDMA_TcdSetTransferConfig` reads each descriptor back, which brings it into the cache. From then on new descriptors stay in the cache. The DMA reads memory and follows those of an earlier picture.
- If the old one is shorter, the display bus waits for words that never come. Every access to the display waits for the bus, **without a limit** (`MCU_CSlow`). The main loop stands still, and after 10 s the freeze watch restarts the Tracker.

## The crash log, with the exact v1.23.0 image
| Log | Meaning |
|---|---|
| PC `0x60101926` | `SpiBus::isWriteDone()`: the wait itself |
| LR `0x600f2131` | `EVE_IsCmdFifoEmpty()`: the screen asks whether the display is ready |
| Step `0x35` | Only the **last step that left a mark**. The wavetable walk had started normally; it did not freeze |
| About 14 s | 4 s of start + 10 s of freeze watch |
| Same with a spare card and without the Workspace | It depends on no file. Projects, wavetables and their numbers are not involved |
| Works without a card | That screen hardly changes, so hardly any list is sent |

## Proof
`tools/perf/display/test_dma_cache.py` runs the real `SpiBus.cpp` and NXP functions against a model of the cache, the DMA and the bus.
| | v1.23.0's driver | Fixed |
|---|---|---|
| Without a cache, as in our emulator | all lists right | all right |
| Write-back cache, as on the Tracker | **wrong from the first list, waits for ever at the 11th** | 2,000 of 2,000 right |
| Cache lines replaced at random | wrong, waits for ever at the 24th | 2,000 of 2,000 right |
| A transfer that stops half-way for another reason | waits for ever | given up after 21 ms, the next list arrives |

**Why no test found it:** the emulated Cortex-M7 has no data cache. All display tests ran there. The new test is in the mandatory suite and must fail with v1.23.0's driver. No other DMA memory is in OC RAM.

## Fix
1. Descriptors and frame commands are written back to memory before each transfer.
2. **No wait on the display's DMA without an end:** after 20 ms (the longest list takes 2.2 ms) it is given up, the bus is reset, and until the next start the screen is sent without DMA.

## Safe Boot (TG-179)
| | |
|---|---|
| By hand | Hold **Shift** while switching on, until the message comes |
| By itself | After two starts in a row that crashed, or three that hung and were switched off |
| Then | The Tracker asks. **Screen button 1:** last project. **8:** new project; the last state is renamed to `Workspace_kept_01`, `_02` ..., never deleted |
| In that session | No display DMA; `/Crafty` and `/DX7` are not read. Wavetable files and own DX7 banks are silent or replaced until the next normal start; the numbers in projects stay as they are |

- After **one** failed start the next already does without display DMA.
- A start counts as finished after 8 s in the Pattern screen. Waiting for a card or for your choice is never a failure.
- The freeze watch now covers the whole start: a loading step that takes over 60 s restarts too.
- **Two risks to the last project closed.** Autosave can no longer write before a project is open. A last project that can't be read was deleted before; now it is kept in the same way.

Tests: start counter (66 and 38 checks), start sequence with a folder as the card (27): waiting over a minute, card out and in, card that can't rename, unreadable project, new card. Nothing on the card changes before the choice.

## TWP-087: a moved folder could be lost (found while testing the repair)
The File Manager came with v1.23.0; v1.22.0 has none. It refuses to move a folder into itself and to touch the open project or the Workspace. Its panes write paths like `Projects//Rollers`, and with the double slash those checks did not match. **With the other side open inside the same folder, Move lost the folder: "Moved 1 item", and it was gone.** Found by pressing 60,000 random buttons. Paths are now made alike before every check; the old code fails the new test. If you used Move in v1.23.0's File Manager, check that nothing is missing.

## Memory
ITC 129,792 B (unchanged), DTC 358,472 B (+32), OC and external RAM unchanged. Start-up audit passes. Full suite with both repairs: 54 of 54; v1.24.0 with them 57 of 57. The v1.23.1 package was made locally, all release checks passed.

## Where it is
`fix/1.23.0-start-freeze` `1b543a64` (from `29d76f2c`) = the source of `release/1.23.1` `5f3e8eb1`; merged into `release/1.24.0`, `feature/project-archive`, `feature/psyn-prototype`.

## Hardware check, before anything else is tested
Keep v1.22.0's firmware file at hand.
1. Install. It must start with your usual card and project. Switch on and off **five times**.
2. Without a card, then put it in.
3. Ten minutes of use: song view, sample editor, Break Lab, playback running. The picture must have no stray or missing parts.
4. **Shift** while switching on; button 1 opens the last project.
5. Again with button 8. `Workspace_kept_01` is on the card, your projects are all there.
6. Send `/TwistedCrash.txt`. No new entries is a pass.

## Result on the Tracker (31 Dec, 19:52)
All six passed: five starts, card put in later, ten minutes of use, Safe Boot with Shift and button 1, with button 8. The log has one new line, the usual restart after an installation. **Not tried on a Tracker:** Safe Boot that comes by itself after failed starts, and the repaired Move (TWP-087).

**21:23: the twelve steps of v1.23.0 as well, 12 of 12.** **Published 21:25** (run 53040722409): https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker/releases/tag/v1.23.1. The published firmware has the SHA-256 of the tested file.

TWP-088 (`fix/1.23.1-shift-start`: a Shift held at power-on could be missed) was only a possibility in a model of the button chip. The Tracker sees the key. **Not used**, the branch is kept.

## Open
- The `sendFailures` count is only seen in measuring images.
- `release/1.24.0`: its release checks (source commit, DTC range) must be renewed before a build.
- Other DMA or timing faults that only the hardware shows can't be excluded: the emulator still has no cache.
- `Workspace_kept_*` folders stay until you delete them.
