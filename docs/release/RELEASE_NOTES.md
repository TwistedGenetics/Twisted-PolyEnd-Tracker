Firmware for the **Polyend Tracker+ only**. Build `__BUILD__`.

**Before you install:** copy your whole SD card to a computer. Then follow `INSTALL_AND_RECOVERY.html`.

## Downloads

| File | What it is |
|---|---|
| `TrackerPlus_Twisted___VER__.ptf` | The firmware |
| `Twisted___VER___SD_Card.zip` | The same firmware, the 2,048 CRAFTY presets and the reverb spaces, ready to unpack onto the SD card |
| `PolyendTracker_CE_Effects.zip` | Sample Editor effects, 20 of them new since v1.22.0. Copy its `Effects` folder to the card; if you moved to the System folder, into `System/Effects` |
| `INSTALL_AND_RECOVERY.html` | Backup, install, going back, recovery |
| `Twisted_Song_Mode_Manual.pdf` | The manual |
| `Recovery_Card_v1.20.1.zip` | The older v1.20.1, for a second, emergency SD card. Don't unpack it onto your normal card |
| `SHA256SUMS.txt`, `TEST_RESULTS.txt`, `BUILD_INFO.txt`, `Twisted_Symbols.zip` | Checks, and symbols for crash reports |

Firmware SHA-256: `__FW_SHA__`

## New in 1.26.0
- **Freeze:** Render Selection turns a synth part into one sample and frees the synth. **Unfreeze** brings back the notes and the synth's sound, also after restarting or on another card. If you changed something there since, it asks first: old notes on free tracks, or replace.
- **Bounce without the master:** Sound: No Master, for Render, Render & Load and Render & Slice.
- **Ducking:** the kick's track turns down the bass, or any tracks and synths you choose.
- **Mixer snapshots:** eight in each project, now, on the next bar or at the end of the pattern, with a fade. They can bring the synths' macros too.
- **Scenes** in the Performance screen: Shift + pads 1 to 8.
- **Up to 64 slices** for each break. Older firmware plays the first 48.
- **More conditions** on the Chance effect: first time, a turn of 3 to 8, and the track to the left. Older firmware plays these notes every time.
- **Morph** between two sounds of a synth, smooth also between different presets of CRAFTY, SUB, SUB2, JUNO and REESE.
- **Pictures** of envelopes and filters in Edit Patch.
- **Export one section** of the song, also as stems.
- **Master EQ in exports**, off until you switch it on.
- **New sample effect:** Variable Rate.
- **Fixed:** if a project can't be saved completely (card full, say), the Tracker tells you **Project NOT saved**. Before, it said nothing.

## New in 1.25.0
- **Pattern Tools:** Conditions (notes that play only in some passes), Snapshots (eight for each project) and Clips (eight for all projects).
- **Undo** in the Pattern screen keeps about 80 to 250 changes instead of 19.
- **Song:** repeat a pattern more or less often with Shift on the tools page.
- **Render & Slice:** a selection becomes a sliced break in a free instrument.
- **Sample Loader:** favourite folders and recent samples (Places), and auto preview with Shift + Preview.
- **Synths:** compare A and B, Mutate on every synth, step through presets with Shift + Left / Right, and choose one kind of preset with Shift + Insert.
- **CRAFTY:** see the wave you hear and its place in the wavetable. A missing wavetable is grey, and a message names it every time you open the part.
- **Backups:** automatic after saving or by time (off until you turn them on), names, and Delete Older. Named backups stay.
- **ZIP files:** make one from an archive, and unpack archives and projects, also from ZIPs made on a computer.
- **Relink Missing** brings lost wavetables back from your archives and backups.
- **Sample effects:** Break Enhancer and Wavetable Morph are new, and the Parallel Compressor hits much harder. Its settings are new too: presets saved with the first one sound different.

## Fixed in 1.25.0
- In the CRAFTY library's search the pads played the synth instead of typing.
- Streamed samples are also read while Mutate checks a sound, and while big preset banks and wavetables are compared.

## New in 1.24.0
- **Break Lab hears the drums:** kicks, snares and hats get their own colours. You can change a slice by hand.
- **Write Beat:** eight jungle, roller, half-time and garage beats from the slices of your break. Press again for another take.
- **Layer:** the hits of a second break, or one drum sample, under the same drums of the first.
- **CRAFTY library, Search:** find presets by a part of their name. Bank back is now Shift + Bank, or Left.
- **Tune a sample:** Shift + Finetune finds its note and makes C play a C.
- **Backups:** File Manager, Shift + Project Tools. One project or all of them; only what has changed is written, and every earlier backup stays. Go back to any of them.
- **Take a project to another card** with all its wavetables, CRAFTY banks and DX7 voices: Collect All, then Restore. Check Project says what is missing.
- **Projects keep their sounds:** the DX7 voices, CRAFTY banks and presets of your own that a project uses are saved in it. Changing your banks no longer changes older projects, once they were saved with this version.
- **Never a wrong sound without a word:** if a sound is missing, or a wavetable file was replaced, a message says so and a plain sound plays instead. The project remembers the original, and it is back as soon as the file is.
- **Pattern Tools:** Random Slices and Ratchets.
- **5 new sample effects:** Reverse Reverb, Granular Cloud, Spectral Freeze, Parallel Compressor and Wavetable Maker.

## New since 1.22.0, first in 1.23.1
- **Safe Boot:** hold **Shift** while switching on until the message comes. The Tracker asks before it opens the last project: screen button 1 opens it, 8 starts a new one. After two starts that failed it asks by itself. Your last state is never deleted: with button 8 it stays on the card as `Workspace_kept_01`. In Safe Boot your own wavetables and DX7 banks are not read; start again normally to have them back.
- **File Manager:** two folders side by side. Copy, move, rename, delete, and look at texts and pictures. A power cut during a copy is tidied up at the next start.
- **System folder (optional):** copies the Tracker's own folders to where Polyend's CE 1.1.1 keeps them, and back.
- **Pattern Tools:** Rotate, Shift Time, Humanise, Mutate, Roll, Groove, Cut Up, Ghost Notes and Morph, while the pattern plays.
- **Track lengths:** each track can have its own. **Max tracks:** 4, 8, 12 or 16 for a project.
- **Song sections:** move a section earlier or later, or copy it.
- **Break Lab:** stretch, pitch, filter and shape single slices; take the groove of a break; your settings come back with the project.
- **2,048 CRAFTY presets.** The 512 you know are the same files. 13 new banks, most for jungle, drum and bass, and garage.
- **Browsing:** one click of the wheel moves one item, SHIFT ten, in every synth list. Favourites with **Insert**. A new wavetable browser with folders.
- **12 new sample effects:** Reese Builder, 808 and Sub, Rave Stab, Drum Bus, Tape Machine, Tape Stop, Frequency Shifter, FM Percussion, Multiband Drive, Resonator Bank, Mid Side and Long Reverb.
- **53 reverb spaces** for Convolution Reverb and Long Reverb.
- **Subfolders** for effects, themes, fonts and DX7 banks.

## Fixed
- **Slice Auto** missed hits that came less than a quarter of a second after another one, so most fast breaks lost some.
- A DX7 voice from one of your own banks could play as the plain default voice after switching on.
- File Manager: when the card failed for a moment during a copy, a folder `~COPYING.TMP` could stay behind. Pattern Mutate could let a roll run on after the selection.
- **Akaizer in the Sample Editor, stereo samples:** at about half of all settings, 150 % and 200 % among them, left and right swapped from grain to grain. It now sounds like the Akaizer play mode. Mono samples were right. **All earlier versions with this effect have the fault.** Samples you have already stretched don't change.
- The same effect on samples imported at half rate used grains twice too long.
- The wavetable list no longer shows files as missing while the card is read again, and a full or failing card can no longer mix up its numbers.

## Changed
- The screen is sent in the background, and mono samples need less work from the processor. How much faster this is on a Tracker has not been measured.
- Patterns, songs and patches without the new functions are meant to sound exactly as in v1.22.0.

## Known limits
- Backups use your last saved state. Old ones are not deleted automatically.
- ZIP files: no passwords, and less than 4 GB.
- An instrument holds 48 slices.
- A project keeps up to three DX7 voices that are not on the card, and CRAFTY banks as far as there is room. Wavetable files are only in archives and backups.
- Break Lab's drums were tested on made-up breaks only. Check the colours on yours.
- A layer is not kept with the project; **Save New** writes it into the new sample.
- An instrument holds 48 slices. The changes of slices are heard in the instrument only after **Save New**.
- Long Reverb leaves out the treble above 10 or 5 kHz in its reverb.
- The new CRAFTY presets were chosen by measurement, not by ear.
- **MIDI clock in and out is untested in this release.**
- There are no Original Tracker or Tracker Mini files: this version is only tested on the Tracker+.
- Saving, Mutate or loading a patch can keep the SD card busy for about a second. A long sample streamed from the card could drop out then.

## Going back to an older version
- Older versions open projects of __VER__, but don't know the sounds kept in them: they use what lies at the old place in your banks.
- v1.22.0 opens projects saved in __VER__. It plays every track at track 1's length and all 16 tracks. If you save a pattern there, its own track lengths are gone. This has not been tried on a Tracker: keep your backup.
- If you moved to the System folder, press **Old Folders** in the File Manager first.
- **v1.20.1 does not have SUB2.** Open the copy of the project from your backup, or change those parts to another synth first.

Unofficial community fork of Polyend Tracker Community Edition. Not made or supported by Polyend.
