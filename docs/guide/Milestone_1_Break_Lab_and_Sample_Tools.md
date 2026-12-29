# Milestone 1: Break Lab and sample tools

Not released and not yet tried on a Tracker. Nothing here changes a sample unless you save it.

## Break Lab (TG-011, 012, 013, 016, 017, 019, 021, 028)
Open: **Sample Playback**, Play Mode **Slice** or **Beat Slice**, **More**, then **Break Lab**. Stop playback first. Samples up to 44 seconds.

It finds the hits and the tempo by itself. Select a slice with **Left / Right** or its pad. Press a screen button, then turn the jog wheel.

| Button | What it does |
|---|---|
| Move | Moves the start of the slice. It is then locked |
| Cut By | At the hits, or into 4, 8, 16, 32 or 64 equal parts |
| Sensitivity | Higher gives more slices |
| Gain | This slice, -24 to +12 dB |
| Reverse | This slice only |
| Lock | Cutting again leaves the slice where it is |
| **More:** Zoom, Crossfade | Crossfade: 0 to 20 ms, only where a slice was changed |
| Tempo | Auto, or the number of beats in the sample |
| Timing | To Pattern: Exact, or on the 1/16 steps |
| To Pattern | Writes the slices to the current pattern, on the track the cursor was on. Notes that are there stay. Undo in the Pattern screen takes it back |
| Keep Slices | Puts the slice markers in the instrument. The button then reads **Undo Keep** and puts the old markers back, until something else changes them |
| Save New | Writes the new break, with gain, reverse and crossfades, to the first empty instrument. The original stays |

Insert adds a slice, Delete removes one, Play plays the whole break. **Limits**
- An instrument holds 48 slices. At 64 parts ("64, hits") only the parts with a hit are kept, so 64 even slices are not possible.
- Gain, reverse and lock are not stored in the project. Save New writes gain and reverse into the new sample; lock lasts until you open another sample.

## Sample Editor
| Effect | For |
|---|---|
| DC Remove (TG-067) | Takes out a constant offset |
| De-click (TG-066) | Repairs single clicks |
| Trim Tail (TG-068) | Cuts silence at the end, with a short fade |
| Loop Crossfade (TG-064) | Makes the loop point smooth |
| Akaizer: Fit Bars, Loop BPM Auto (TG-034, 044) | Fits a loop to a number of bars; finds its tempo |
| Amiga Sampler, 8-Bit, 12-Bit Sampler (TG-037, 038, 039) | Copy the three `.ptfx` files to `/Effects` on the card |
| Analog Kick | Same sound; the click at its very end is gone |

Undo works as with every effect.

## Batch Normalise (TG-065)
**Sample Loader:** hold Shift and select several WAV files. **Import** becomes **Normalise**. The copies, loudest point at -0.3 dB, go to a folder `Normalised` beside the originals. Loop points stay. A file that is there already is left alone.

## Song Mode
When the next pattern can't be read in time, the current one repeats until it can. It used to play the old notes under the new pattern's number, and could save them over it.
