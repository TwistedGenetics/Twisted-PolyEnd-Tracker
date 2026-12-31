# Milestone 4: pattern tools, track lengths and song sections

Not released and not yet tried on a Tracker. Your existing patterns and songs play as before.

## Pattern Tools
**Pattern screen, Rec on (red), More twice, Pattern Tools.** Select steps first; without a selection the tools work on the whole track the cursor is on.

Choose a tool, then a setting with its screen button or **Left / Right**, and turn the jog wheel. The pattern changes as you turn, so you can listen while it plays.
- **Revert** puts the pattern back as it was. **Keep** leaves it. **Undo** works afterwards.
- Leaving the screen, or another pattern coming up in a song, keeps the changes.
- Pads, MIDI notes and recording don't write into the pattern while a tool is open.

| Tool | Settings |
|---|---|
| **Rotate** | Moves everything round inside the selection, by steps. **What:** all, notes, or effects only |
| **Shift Time** | Moves the notes earlier or later by 1/48 of a step, up to 8 steps. A note that leaves one end comes back at the other. No note is lost: if two would meet, the first waits at the end of its own step |
| **Humanise** | **Amount** 0 to 100 %, on **Timing**, **Volume** or both. **Take** gives another variation. A pattern can only play a note later than its step, so notes on the grid drift later, by a third of a step at most |
| **Mutate** | **Intensity** 0 to 100 % and **Take**. Each of **Notes**, **Rhythm**, **Volume** and **Effects** can be locked. New notes come from the same track in the selection: slices stay slices, a line stays in its key |
| **Roll** | Repeats the first note of the selection from one rate to another: speeds up or slows down, from 1 hit in 4 steps to 16 in a step. **Volume** flat, rising or falling |
| **Track Length** | See below |

## Track Length
Gives a track its own length, from 1 step up to the pattern's. It then goes round by itself, against the others. Turn it to the top for **Pattern** again.
- **Track 1 is the pattern's length.** The pattern ends when track 1 does. In a song, all tracks start together with the next pattern.
- Steps after the end of a shorter track are not shown and not played, but they are still there when you make it longer.
- Each track with its own length has its own grey play line.
- A looped selection plays the steps as selected.

**Older firmware (v1.22.0 and before, and Polyend's) plays every track at track 1's length.** Your notes are not changed. If you save the pattern there, the track lengths are gone, and the Tracker tells you when you open it here again.

## Song sections
Song screen, **Insert** for the tools, **Rec** on, hold **Shift**:

| Button | Does |
|---|---|
| Shift + 2 | Section Earlier: changes places with the section before |
| Shift + 3 | Section Later: changes places with the one after |
| Shift + 5 | Section Copy: the same slots again, right after it |

They work on the section the selected slot is in. Only the order in the song changes, not the patterns. While the song plays, it goes on from the slot that is playing. There is no Undo in the song list: move the section back, or delete the copied slots.

## Break Lab remembers
Slice places, gain, reverse, lock, tempo and the settings of a sample come back when you open it in Break Lab again, also after a restart. They are saved with the project, in a file of their own that other firmware ignores. The sound of the instrument still only changes with **Save New**. If you move the slice markers in Sample Playback meanwhile, those markers win, and the slices that are still there keep their gain and lock.
