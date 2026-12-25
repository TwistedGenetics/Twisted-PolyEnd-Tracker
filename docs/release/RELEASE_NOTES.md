Firmware for the **Polyend Tracker+ only**. Build `__BUILD__`.

**Before you install:** copy your whole SD card to a computer. Then follow `INSTALL_AND_RECOVERY.html`.

## Downloads

| File | What it is |
|---|---|
| `TrackerPlus_Twisted___VER__.ptf` | The firmware |
| `Twisted___VER___SD_Card.zip` | The same firmware and the 512 CRAFTY presets, ready to unpack onto the SD card |
| `INSTALL_AND_RECOVERY.html` | Backup, install, going back, recovery |
| `Twisted_Song_Mode_Manual.pdf` | The manual |
| `Recovery_Card_v1.20.1.zip` | The older v1.20.1, for a second, emergency SD card. Don't unpack it onto your normal card |
| `PolyendTracker_CE_Effects.zip` | Sample Editor effects |
| `SHA256SUMS.txt`, `TEST_RESULTS.txt`, `BUILD_INFO.txt`, `Twisted_Symbols.zip` | Checks, and symbols for crash reports |

Firmware SHA-256: `__FW_SHA__`

## New
- **SUB2:** a new bass synth with a clean sub layer and 128 presets. SUB is unchanged.
- **CRAFTY Library:** 512 presets in 10 banks on the SD card, plus your own in My Presets.
- **CRAFTY Mutate:** varies a patch from 0 to 100 %, with Undo, Revert, Keep and Locks.
- CRAFTY Library presets keep their wavetable files.
- **Octave and key from the Pattern Editor:** hold NOTE, then use the screen buttons.

## Fixed
- Memory damage and crashes when choosing synth instruments, found in testing. **v1.20.1 still has this fault.**

## Changed
- Synth code reworked to use less processor time. No figure is claimed: the benchmarks were not run.

## Known limits
- **MIDI clock in and out is untested in this release.** The owner waived the test on 24 December 2026.
- There are no Original Tracker or Tracker Mini files: this version has only been tested on the Tracker+.
- Saving, Mutate or loading a patch can keep the SD card busy for about a second. A long sample streamed from the card could drop out then. It did not in testing.
- Loading a synth patch while playing may click.
- While the Tracker re-reads the wavetable folders, a file can briefly show as missing. Wait a moment and choose it again. (Also in v1.20.1.)
- If the card is full or has errors, the wavetable list can be damaged, and a project may then play the wrong wavetable. Keep free space on the card. (Also in v1.20.1.)
- Loading a preset whose wavetable file is missing asks first. This was tested on a computer, not on a Tracker.

## Going back to an older version
- **v1.20.1 does not have SUB2.** What it does with a project that uses SUB2 is not tested. Open the copy of the project from your backup, or change those parts to another synth first.
- v1.20.1 has no CRAFTY Library and ignores the preset banks.
- The test builds `f92b542` and `9254890` refuse the My Presets bank once it holds a preset with a wavetable file. They don't damage it.

Unofficial community fork of Polyend Tracker Community Edition. Not made or supported by Polyend.
