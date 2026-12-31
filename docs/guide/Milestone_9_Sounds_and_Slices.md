# Milestone 9: 2,048 CRAFTY presets, better browsing, single slices, reverb spaces

Not released and not yet tried on a Tracker. Existing projects, patches and presets stay as they are.

## Lists: one click, one item
The jog wheel used to speed up in lists, so three quick clicks could jump 14 places. In all synth lists (wavetables, CRAFTY library, SUB2, DX7 and every other Preset list, saved patches) and for slices in Break Lab:

- one click moves **one** item; with **SHIFT** held, **ten**
- while you turn fast only the list moves. The sound loads when you stop
- **Insert** makes a preset, a saved patch or a wavetable a **favourite**, in every synth, and again to undo it. A favourite has a `*`
- **SHIFT + Insert** in a synth's Preset list: the wheel stops only at favourites. Again for all presets
- DX7 banks may lie in folders inside `DX7`. A favourite DX7 voice is known by its bank number and name: if you change the banks on the card, it may lose its mark

## CRAFTY wavetables
**Edit, Oscillators.** Each table now has three rows:

| Row | |
|---|---|
| **Table 1 Folder** | Off, **Favourites** (once you have some), then your folders |
| **Table 1 File** | The files of that folder, stopping at both ends |
| **Table 1 Status** | `12/128 Loaded`. Also Loading, Missing, Not a WAV, Bad format, Read error, Silent file |

## CRAFTY library: 2,048 presets
**Load, Library.** The 512 you know are unchanged. 13 new banks:

| Bank | Presets | Bank | Presets |
|---|---|---|---|
| 11 Reese Vol 2 | 208 | 18 Rave and Hardcore | 96 |
| 12 Jungle Basses Vol 2 | 144 | 19 Jungle Pads and Strings | 128 |
| 13 Rollers and Techstep | 160 | 20 Atmospheres Vol 2 | 128 |
| 14 Speed Garage Vol 2 | 128 | 21 Leads Vol 2 | 64 |
| 15 UK Garage Basses | 128 | 22 Plucks and Bells Vol 2 | 80 |
| 16 House Basses | 112 | 23 Dub Sirens and Space | 48 |
| 17 House Keys and Stabs | 112 | | |

- **Favourites** is the first bank in the list; **Load** puts a preset from it on the part like any other
- the bank with your part's sound opens by itself a moment later, marked `=`, unless you have already started to turn

Copy the bank files to `Crafty/Banks/Library`.

## Break Lab: work on single slices
**More** now leads to five pages. The two new ones change only the slice that is selected. Nothing touches your sample: **Save New** writes the result to a new instrument.

| Page 4 | |
|---|---|
| **Stretch** | The Akaizer's vintage timestretch, 25 to 2,000 % |
| **Length** | Makes the hit last a note value, 1/32 to 2 bars, triplets and dotted, at the break's tempo |
| **Cycle** | The size of the stretch's grains, for the whole break: small buzzes, large stutters |
| **Keep Time** | Off: a longer hit makes the break longer. On: every hit stays in its place and longer ones are cut off |
| **Play Slice** | Hear it. The pads play slices with their changes too, one at a time |
| **Reset Slice, Reset All** | As recorded. Press again to undo |

| Page 5 | |
|---|---|
| **Pitch** | 24 semitones up or down. Alone it works like a sampler: higher is shorter. With Stretch or Length the hit keeps the length you chose |
| **Filter** | Left: low-pass. Right: high-pass |
| **Bits** | 16 down to 4 |
| **Attack, Decay** | Softer start; dies away sooner |
| **To All** | Copies pitch, filter, bits, attack and decay to every slice. Press again to undo |

The changes are remembered with the project, like gain and reverse.

## Reverb spaces
Copy the folder `Impulse Responses` to the card: 53 rooms, halls, plates, springs, gates, dub spaces, speakers and stranger things, all made for this firmware and free to use. In the Sample Editor choose **Convolution Reverb** or the new **Long Reverb** and pick a file.

- **Convolution Reverb** is the brighter one and uses the first 0.56 seconds of a file: rooms, plates, gates, speakers
- **Long Reverb** uses 1.1 or 2.2 seconds, without the top end: halls, dub. Files marked **(Long)** are made for it

Dark files are louder than bright ones in Convolution Reverb: turn **Mix** down for those.
