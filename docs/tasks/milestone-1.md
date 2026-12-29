# Milestone 1: Break Lab, sample tools, safe Polyend 1.1.1 fixes (29 Dec 2026)

For ChatGPT's review. Branch `feature/milestone-1` `e7cb490b`, on v1.21.0's source. **Local builds only: no GitHub run, no package, not tried on a Tracker, not merged.**
How each feature is used: `docs/guide/Milestone_1_Break_Lab_and_Sample_Tools.md` on that branch.

## In it
- All 18 items of D4: TG-011, 012, 013, 016, 017, 019, 021, 028, 034, 037, 038, 039, 044, 064, 065, 066, 067, 068
- D2: the pattern repeats when the next isn't ready; the next is asked for about 200 ms ahead. D3: only the last 5 ms of Analog Kick changed
- 93 Polyend fixes; new since `c0e6eef`: radio (`07265ce2`, `d8b68fee`) and USB audio unplugging (`db397a4f`)
- Faults found on the way, with their fixes: TWP-081 (other samples overwritten above about 43 MB; Auto Slice still open), TWP-082 (a recent change undone when a sample is saved)

## Protections
| Rule | How |
|---|---|
| Originals | Break Lab and Normalise only write new instruments or files. Keep Slices and To Pattern change slice markers and the pattern; the pattern has Undo, the markers don't |
| Formats | Project, pattern and instrument files unchanged. Slice gain, reverse and lock are not stored: there is no room in the instrument file. Save New writes them into the sound; lock lasts until another sample is opened |
| Sample memory | Unchanged |
| Sound | No change to any engine or the sample player |

## Limitations (recorded after the review of 29 Dec; provisionally accepted for development, not on hardware)
| Limitation | State |
|---|---|
| 48 markers in an instrument, 64 divisions offered (TG-013) | Remains: 64 keeps only the parts with a hit. More markers need a new instrument file version |
| Slice gain, reverse and lock are not stored (TG-016, 017, 019) | Remains: Save New writes gain and reverse into the sound; lock is lost when another sample is opened |
| No Undo for Keep Slices | Fixed on `feature/milestone-2` `6054e2e2` |
| Auto Slice could overwrite other samples (TWP-081) | Fixed on `feature/milestone-2` `6054e2e2`. **No release may be made from `feature/milestone-1` alone** |

## Checks on `e7cb490b`
| Check | Result |
|---|---|
| Mandatory tests | 27 of 27 pass, 6 of them new. ARM comparison: 0 differences |
| Fast RAM (ITC) | 128,312 of 131,064 B: 496 B more than v1.21.0; no new calls into flash |
| DTC / external RAM | 354,004 of 360,448 B / 21.9 KB free |
| Stack (CRAFTY library chain) | 7,272 B, unchanged, as accepted for `fc60c05` |
| Start-up audit (IR-013) | Pass. It would have failed on a first version of mine: fixed before this commit |
| Original Tracker and Mini | Built before the last commit, which only corrects a menu count |
| Break Lab screen | Pressed and turned at random 16,000 times on a computer against stand-ins for the hardware |

Not proven: hit and tempo detection on real breaks (tested on 300 generated ones), how the screens look, and speed on the unit.

## Then
`feature/milestone-2`: MIDI Program Change (CE-049) and note display (CE-053) are ported and build. Next is Polyend's file browser, which CE-041, 043 and 050 need.
