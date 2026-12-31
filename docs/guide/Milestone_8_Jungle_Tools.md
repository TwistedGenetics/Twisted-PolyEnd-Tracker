# Milestone 8: grooves, cut-up breaks and new sample effects

Not released and not yet tried on a Tracker. Existing patterns, projects and effects stay as they are.

## Four more Pattern Tools
**Pattern screen, Rec on (red), More twice, Pattern Tools, then More.** They work like the others: select steps first (or the whole track is used), turn the jog wheel and listen while it plays. **Revert**, **Keep** and **Undo** as before.

| Tool | Settings |
|---|---|
| **Groove** | **Groove:** Straight, Swing 54 to 66, 2-Step, Lazy Snare, Roller, Drag, Bounce, the groove last taken in Break Lab, or one of your own four. **Amount** 0 to 100 %: at 100 every note is exactly where the groove has it, so **Straight** puts notes back on the grid. **Timing** and **Volume** on or off. **Take Groove** keeps the timing and volume of the selected notes as one of your own |
| **Cut Up** | Rearranges a break. **Amount**, **Take** (another version), **Block** 1, 2, 4 or 8 steps, **Repeats** (stutters), **Keep** nothing, beat 1, or beats 1, 2 and 4. All selected tracks are cut alike, so layers stay together |
| **Ghost Notes** | Adds quiet copies of the hits beside them on empty steps, mostly between the 1/8s. **Amount**, **Take**, **Level** against the hit, **Late** up to so many 1/48 of a step |
| **Morph** | Turns this pattern into another one, step by step. **With** which pattern, **Amount**, **Take**, **Block** (steps that change together), **Tracks** each by itself or together |

- Your four grooves are kept in `Grooves` on the card, for all projects. The button shows where the next one goes. When all four are used, turn **Groove** to the one to replace first.
- To give the hats the feel of a break: select the break's track, **Take Groove**, **Revert**, go to the hats, **Groove**, choose **Mine 1**, turn **Amount** up.
- A ghost note on the same track cuts off the slice before it, as in any tracker. Use another track if you want both to ring.
- **Morph** reads the other pattern from the card. Your changes to it are included once you have left it.

## Eleven new effects for the Sample Editor
Copy the `.ptfx` files to the `Effects` folder. They use no memory unless you open them.

| Effect | For |
|---|---|
| **Reese Builder** | Detuned saws or squares through a moving filter, with a clean sub. The whole sample loops without a click: switch the loop on over its full length. **Turns** is how often the filter goes round in the loop |
| **808 and Sub** | A sine that drops to its note. Drive 0 and Click 0 for a clean sub, more for an 808. **Slide** bends it over its whole length |
| **Rave Stab** | Ten chords in four waves behind a falling filter, sampled as one note to play up and down |
| **Drum Bus** | Punch, Glue, Drive, Low, High, Mix for a whole break. Everything at 0 leaves it untouched |
| **Tape Machine** | Wow, flutter, saturation, lost treble, a bass bump and hiss; **Copies** sends it round up to four times. The sound starts up to 5 ms later, depending on Wow |
| **Tape Stop** | Stops or starts the turntable anywhere in the sample |
| **Frequency Shifter** | Moves everything by the same Hz: metal, bells, wide Reeses with **Sides** on Opposite |
| **FM Percussion** | Toms, zaps, bells, rims and hats from two sines and noise |
| **Multiband Drive** | Drives low, mid and high by themselves: grit on a Reese while the sub stays clean. Soft, hard or folded |
| **Resonator Bank** | Tuned strings that ring when the sound hits them: chords out of breaks and voices. Add silence first to hear them die away |
| **Mid Side** | Level of middle and sides, and a mono bass below **MonoLo** |

## Subfolders
Effects, themes and fonts may lie one folder deeper, for example `Effects/Drums`. Presets still find an effect you have moved.
