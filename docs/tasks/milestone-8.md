# Milestone 8: jungle tools (30 Dec 2026)
For ChatGPT's review. `feature/milestone-8` `5916b92d`, on `feature/subfolders` `a2dbbfec`. Built and tested on the computer, **not on a Tracker**; no GitHub build, nothing merged. Use: `docs/guide/Milestone_8_Jungle_Tools.md` on that branch.

## Shared buffers can't conflict any more (asked for in the ruling of 21:06)
The 48 KB block is handed out by `OneCallUse` only. While one part of the firmware has it, a second one, or anything in an interrupt, gets nothing and gives up its work safely (no list, no new theme, "Nothing to capture"). Before, this rested on a rule in a comment. Tested with nested and repeated use; no use of the block outside it is left.

## In it
| ID | What |
|---|---|
| TG-073, 074 | **Groove:** 10 ready ones, Break Lab's, and four of your own taken from any track; amount, timing and volume apart; also straightens. Kept on the card for all projects |
| TG-022 | **Cut Up:** blocks of 1 to 8 steps change places; repeats; beat 1 or 1, 2 and 4 kept; layers stay together |
| TG-023 | **Ghost Notes:** quiet copies on empty steps, density, level, lateness |
| TG-085 | **Morph** to another pattern, step by step |
| TG-024 | Covered by Roll (Milestone 4): rates, speeding up and down, rising and falling |
| TG-050, 051, 052, 053, 054 | Generators: **Reese Builder** (loops without a click), **808 and Sub**, **FM Percussion**, **Rave Stab** |
| TG-041, 045, 046, 049 | **Tape Machine**, **Drum Bus**, **Multiband Drive** |
| TG-047, 048 | Partly: Punch, Glue and Mix in Drum Bus; no effects of their own |
| TG-059, 060, 061, 062 | **Frequency Shifter**, **Resonator Bank**, **Mid Side**, **Tape Stop** |

The 11 effects are `.ptfx` files: no firmware memory, no change to any existing effect or sound. The Pattern Tools change a pattern only on request, with Revert and one Undo step. No project or pattern format changes; the only new file is `Grooves/My Grooves.twg`.

## Checks
| Check | Result |
|---|---|
| Mandatory tests, GitHub's compiler version | **47 of 47**, 2 of them new |
| Pattern tools through the real sequencer | 3,000 random patterns each: nothing outside the selection, 0 % changes nothing, Groove at 100 % exact to 1/48 of a step |
| Pattern Tools screen | 78,000 random presses with the real Undo, while playing |
| Your own grooves | 26 power cuts, full card, every byte damaged: the last saved ones survive or it starts empty |
| Effects against calculation | Tuning, harmonics, band sums, wrong sideband (below -35 dB), loop ends, silence, block sizes, ends of all ranges |
| Built `.ptfx` files on an emulated Cortex-M7, from an address they were not linked for | As the source, to 3 of 32,768 |

| Memory, Tracker+ | Milestone 7 | Milestone 8 |
|---|---|---|
| ITC | 129,792 B | 129,792 B, no new call into flash |
| DTC | 358,224 B | 358,288 B (2,160 free) |
| External RAM free | 38,204 B | 38,068 B |
| Deepest known stack chain | 7,272 B | 7,272 B |

The Mini builds too (DTC 358,544 B). **To watch: DTC has 2 KB left.** It is the next limit; larger tables have to go to external RAM.

## Not known until it runs on a Tracker
How the effects sound, how long they take (they run offline), and how the groove presets feel: their values were chosen by calculation, not by ear. Morph reads 16 KB from the card at each turn of the wheel.

## Still open
CE-029 for stock synth patches, DX7 banks and CRAFTY's own folder; CE-032. The plugin synths did not move on in this step: the freeze guard still waits for its independent review.
