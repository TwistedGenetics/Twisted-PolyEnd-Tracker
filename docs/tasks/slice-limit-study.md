# More than 48 slices: study (TG-013), 1 Jan 2027
**Result: possible without breaking old projects, but it touches the live sample engine. Recommended as a milestone of its own after v1.25.0. Nothing is built.**

## Why 48
`strInstrument` holds `uint16_t slices[48]`, and that structure is the instrument file (`.pti`, `.mti`, version 9). It is used in more than ten source files: the two slice play modes, the slice cache of streamed samples, the sequencer's slice effect, the Sample Playback screen, Break Lab and the Pattern Tools. The 48 pads are the other half of it.

## Ways to 64 parts
| Way | Old projects and firmware | Cost | Verdict |
|---|---|---|---|
| A. New instrument format with 64 places | Older firmware and Polyend's refuse the file | Small | **No:** breaks sharing |
| B. Places 49 to 64 in a file beside the patterns (as names of sections do) | Older firmware opens it and has the first 48. Saved there, the rest is ignored by us if the first 48 have changed | 1.5 KB for the places, 6 KB for the cache of streamed samples, in external RAM (23 KB free). Every place that copies, clears, loads or undoes an instrument must take the extra ones along; they still have to be listed | **Recommended.** All 48 or fewer: the same code path and sound as today |
| C. Two instruments of 32 | Works everywhere today | Twice the sample memory, unless the sample is streamed | Possible at once, by hand |
| D. Only parts that a hit falls in | Works everywhere | None | **What Break Lab does now** |

## With B
- Slices 49 to 64 are played by notes, patterns and the slice effect; the pads reach 48, the rest with Octave.
- `.pti` instruments on the card keep 48: the message says how many were left out.
- Tests: every old file gives the same sound to the bit; files with 64 opened and saved by v1.24.0's source; copy, undo and delete of instruments; power cuts.
- **Needs ChatGPT's yes**, as it is a new file in the project and a change in the live engine. The Akaizer engine is not touched.
