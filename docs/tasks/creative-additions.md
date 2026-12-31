# Creative additions after v1.23.0 (31 Dec 2026)
For a later package, not in v1.23.0. `feature/creative-effects`, on `5c9e5cad`. Tested on the computer only, not on a Tracker. Use: `docs/guide/Creative_Effects.md` on that branch.

| ID | What |
|---|---|
| TG-063 | **Reverse Reverb**, sample effect: swells up to each hit |
| TG-058 | **Granular Cloud**, sample effect, with a tail after the end |
| TG-057 | **Spectral Freeze**, sample effect: holds the end or any moment for up to 10 s |
| TG-048 | **Parallel Compressor**, sample effect: a squeezed copy under the sound (added after the full suite; both effect tests repeated) |
| TG-055, 056 | **Wavetable Maker**, generator: 16 to 64 waves from one built-in wave to another. Morphing two wavetable files is not in it |
| TG-081, 082 | **Random Slices**, Pattern Tool: any, as played, or near. Written into the pattern; new slices on every pass would need a new step effect |
| TG-079 | **Ratchets**, Pattern Tool: rolls that last one step |

**Memory:** ITC, DTC, OC and external RAM as v1.23.0, to the byte. The effects are files on the card.
**Corrected on the way:** Pattern Mutate could put a roll on the last step of a selection; it then went on after it. This is in the v1.23.0 candidate too: harmless, Revert or Undo takes it away. Not worth another build.

**Checks:** effects block by block, any block size, ends of every range, mono, silence, and as built files on the emulated processor (at most 2 of 32,768 away from the computer). The tools through the firmware's real sequencer as heard notes, and 77,000 random presses on the real screen. Full suite: 52 of 52 (g++ 11)
**Not known:** how they sound to Jamie, and how long Reverse Reverb takes on the unit.
