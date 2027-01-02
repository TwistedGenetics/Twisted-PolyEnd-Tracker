# v1.24.0: Break Lab drums and layers, search, tuning, backup

## Break Lab, page 3: Drum, Beat, Write Beat
- Each slice is heard as a **kick, snare or hat**; its marker has the colour. It compares the slices of the break with each other, so it works best on a whole break. **Drum** and the jog change it by hand; the choice is kept with the project.
- **Beat** chooses a pattern. **Write Beat** writes it with this break's slices on the track you were on in the Pattern screen (1 to 8), from the first step to the last. Press again for another take; every second take ends each four bars with a fill (patterns of 64 steps or more). Notes of other instruments stay. Undo in the Pattern screen.

## Break Lab, page 6: Layer
Lays the hits of another instrument under this break: kick under kick, snare under snare.

| Button | |
|---|---|
| **Layer** | Jog: the other instrument, or Off. One without slices, such as a single kick, is used for every hit |
| **Level** | Jog: -24 to +12 dB |
| **Kicks, Snares, Hats, Others** | Which hits get a layer. The number says how many the other sample has; they are used in turn |
| | **v1.27.0:** press again for **Replace**: the break's own hit goes and only the other one plays. Press once more for Off |
| **Play Slice** | The slice with its layer. Play plays the whole break |

**Save New** writes it to a new instrument; the original stays. The layer is not kept with the project. "Can't" means that the other sample lies in the memory that Break Lab works in: load it as Stream.

## CRAFTY library: Search
**Search**, type a part of the name (small or capital letters), **Search** again. The found presets are in the first bank of the list and work like any other: they play, load and become favourites. More than 1,024 results come in pages: turn on past the end of the list for the next, back over the start for the one before. Search with nothing typed brings the favourites back. Bank back: **Shift + Bank +**, or Left.

If the screen says that part of the library is missing, copy the `Crafty` folder of this version to the card.

## Tune a sample
Instrument Parameters, playback stopped: **Shift + Finetune** finds the sample's note and sets Tune and Finetune so that C plays a C.

## Back up the project
File Manager, hold Shift: **Back Up Project** copies the project, as last saved, to `Project Backups`: a numbered backup that only writes what has changed. Nothing is ever replaced. More: section 30 of the manual. If the card is too full, nothing is copied and it says so.
