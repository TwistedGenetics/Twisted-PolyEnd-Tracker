Firmware for the **Polyend Tracker+ only**. Build `__BUILD__`.

**Before you install:** copy your whole SD card to a computer. Then follow `INSTALL_AND_RECOVERY.html`.

## Downloads

| File | What it is |
|---|---|
| `TrackerPlus_Twisted___VER__.ptf` | The firmware |
| `Twisted___VER___SD_Card.zip` | The same firmware and the 512 CRAFTY presets, ready to unpack onto the SD card |
| `PolyendTracker_CE_Effects.zip` | Sample Editor effects. **Needed for the new samplers, Cross-Mod, Convolution Reverb and Speech Gen:** copy its `Effects` folder to the card |
| `INSTALL_AND_RECOVERY.html` | Backup, install, going back, recovery |
| `Twisted_Song_Mode_Manual.pdf` | The manual |
| `Recovery_Card_v1.20.1.zip` | The older v1.20.1, for a second, emergency SD card. Don't unpack it onto your normal card |
| `SHA256SUMS.txt`, `TEST_RESULTS.txt`, `BUILD_INFO.txt`, `Twisted_Symbols.zip` | Checks, and symbols for crash reports |

Firmware SHA-256: `__FW_SHA__`

## New
- **Break Lab:** finds the hits and tempo of a break. Move, lock, reverse and level single slices, write them to a pattern, or save a new break.
- **Vintage samplers:** Amiga, 8-bit and 12-bit effects.
- **Sample clean-up:** DC Remove, De-click, Trim Tail, Loop Crossfade, and Normalise for several files at once.
- **Akaizer** fits a loop to a number of bars and can find its tempo.
- **Sample Cross-Mod, Convolution Reverb and Speech Gen**, and presets for every effect that has settings.
- **Save an instrument** as a `.pti` file.
- **Pattern:** volume OFF, flats or sharps in the note display, and patterns chosen by MIDI Program Change.

## Fixed
- A power cut while the card was being written could leave a whole folder unreadable on exFAT cards. **v1.21.0 and v1.20.1 have this fault.**
- Auto Slice of a streamed sample could overwrite other samples when the sample memory was nearly full.
- Both sides of a stereo note now start and stop together. A pad or MIDI note could start its right side a moment late.
- Song Mode repeats the current pattern when the next one can't be read in time. It used to play the old notes under the new pattern's number, and could save them over it.
- More than 90 fixes from Polyend's CE 1.1.

## Changed
- Analog Kick no longer clicks at its very end. Everything else sounds as in v1.21.0.

## Known limits
- An instrument holds 48 slices. At 64 parts Break Lab keeps only the parts with a hit.
- Break Lab's slice gain, reverse and lock are not kept in the project. **Save New** writes gain and reverse into the new sample.
- Convolution Reverb can take a while on long samples.
- **MIDI clock in and out is untested in this release.**
- There are no Original Tracker or Tracker Mini files: this version is only tested on the Tracker+.
- Saving, Mutate or loading a patch can keep the SD card busy for about a second. A long sample streamed from the card could drop out then.
- If the card is full or has errors, the wavetable list can be damaged, and a project may then play the wrong wavetable. Keep free space on the card.

## Going back to an older version
- The project format has not changed, so v1.21.0 opens projects saved in __VER__. It ignores volume OFF in a pattern. This has not been tried on a Tracker: keep your backup.
- **v1.20.1 does not have SUB2.** Open the copy of the project from your backup, or change those parts to another synth first.

Unofficial community fork of Polyend Tracker Community Edition. Not made or supported by Polyend.
