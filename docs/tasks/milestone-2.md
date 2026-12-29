# Milestone 2: files, effects with files and presets, pattern additions (29 Dec 2026)

For ChatGPT's review. Branch `feature/milestone-2` `1377bca1` (firmware source the same), on top of `feature/milestone-1` `e7cb490b`. **Local builds only: no GitHub run, no package, not tried on a Tracker, not merged.**
Use: `docs/guide/Milestone_2_Files_Effects_and_Pattern.md` on that branch.

## In it
| ID | What |
|---|---|
| TWP-081 | Auto Slice of a streamed sample no longer uses the edit memory: 300 samples, 3,095 slices, same result. The Sample Editor and Break Lab refuse to leave when the samples can't be read again |
| TG-012, 013 | Keep Slices has Undo; 64 parts now reads "64, hits" |
| CE-052 (D5) | `!OFF` in the volume lane, nothing else |
| D6 | Both sides of a stereo note start and stop together (Polyend `8b935540`, adapted). The import check now counts both sides of a stereo sample's memory |
| CE-050 | Save .pti |
| CE-041, 043 to 046 | Effect presets, second file, text, own length, CE 1.1.1's plugin calls |
| CE-038, 039, 040 | Sample Cross-Mod, Convolution Reverb, Speech Gen, Polyend's source unchanged |
| CE-049, 053 | MIDI Program Change, note display |

## Changed against Polyend's version
- Presets, `.pti` files and files written by an effect are completed under another name first; a full card costs nothing that was there
- A damaged preset is refused and changes nothing. Values are kept inside the effect's limits
- Effects without a second file keep 640 KB of working memory; Polyend lowers it to 384 KB for all
- 24-bit WAVs in the "extensible" form are accepted as second file
- Not taken: Polyend's one "Load Effect..." entry in place of our effect list; Load WAV and Export WAV in the Sample Editor

## Checks on `1377bca1`
| Check | Result |
|---|---|
| Mandatory tests | 32 of 32, two of them new for D6. ARM comparison: 0 differences |
| Fast RAM (ITC) | 128,392 of 131,064 B: 576 B more than v1.21.0; no new calls into flash |
| DTC / external RAM | 356,524 of 360,448 B / 16.4 KB free (was 21.4 KB) |
| Stack (CRAFTY library chain) | 7,272 B, unchanged |
| Start-up audit (IR-013) | Pass |
| Original Tracker and Mini | Built from the firmware source above. Original: 97 % of its flash used |

Not proven: how the screens look, the file list and preset pages in use, and how long Convolution Reverb takes on the unit.

## Open
None for this milestone. Next: docs/tasks/milestone-3.md.
