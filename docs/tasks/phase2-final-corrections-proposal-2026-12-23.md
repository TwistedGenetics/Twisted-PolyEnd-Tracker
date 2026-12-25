# Phase 2 final corrections: proposal (23 Dec 2026)

For ChatGPT's review. Investigation and proposal only: no source change, no build. Base for the fixes: `9254890`.

## Issue A: the Save As label (TWP-073). Cause confirmed in the code

It is a position fault, not text that is too long. `mutShow()` (`CraftyLibraryUi.cpp:699`) centres the fifth label at
x = 400, the line **between** buttons 4 and 5. Every other label is centred in its own button; this one belongs at 450.

| | Text "Save As" (55 px, from the font's own widths) | Button 5 (403–497 px) |
|---|---|---|
| Now | 373–427: 30 px of it lies outside | Clipped or over the edge |
| Proposed | 423–477 | Fits, 20 px clear on each side; "Preset" is narrower (43 px) |

    -    display.setControlPosition(IE->label[4], (800 / 8) * 4, -1);
    +    display.setControlPosition(IE->label[4], (800 / 8) * 4 + (800 / 16), -1);

The text stays "Save As / Preset". No other control moves. The fault has been there since the page was written (`d65d941`).
**Test:** extend `test_ui_text.py`: each label on the Mutate, Locks and Library screens lies inside its own button,
measured with the font's widths. It must fail on `9254890`.

## Issue B: "1 value can't be kept" (TWP-074)

### What cannot be kept

A CRAFTY part is a preset, 82 values, and two wavetable file numbers (**Table 1 File**, **Table 2 File**).

| Part built on | Values and arp pattern | Wavetable files |
|---|---|---|
| A factory or Library preset | **Always exact.** 1,280,000 random parts over all 64 factory presets, using the firmware's own rule: 0 not exact | **Lost.** `makeEntry()` adds one to the count and the preset plays the banks instead |
| A user preset from `Crafty Synth.user` (slots 65–192) | Can miss a value: a stepped setting stored between the Tracker's choices, or its arp pattern | Lost, as above |

So on a factory or Library preset, "1 value" can only mean wavetable files. It says 1 even when **both** are lost. The
**Random** button makes this common: with wavetables on the card, each table has an even chance of getting a file.
**Most likely cause of Jamie's warning; to confirm:** is Table 1 File or Table 2 File set to anything but "Off (Bank)" on that patch?

### The brief's questions

| Question | Answer |
|---|---|
| Are external wavetables involved? | Very likely (above) |
| Can the library format hold the complete patch? | Yes, for the wavetable case. Each entry has 8 reserved bytes, written as zero and not checked by the reader. An entry already holds every value and the pattern |
| Does normal patch saving keep it? | By reading, yes: **Edit → Save As** stores the part's own values, table numbers included, and does not convert them. On the same card, as the numbers come from that card's `/Crafty/TableIndex.txt`. Not tested on hardware |
| Expected or a defect? | The warning is right and must stay. Losing the files is a **correctable limitation**; the wording is a defect (it does not say what is lost, and counts two files as one) |

### Proposed solution: keep a reference to each wavetable file

1. The 8 reserved bytes hold two 32-bit fingerprints of the files' paths; 0 means none. **Not the file numbers**: those belong to one card, so an exported bank could silently play the wrong table on another.
2. Save As writes them. It warns if a file cannot be identified for certain (not in the index, or two paths with one fingerprint).
3. Library preview and load find the file by its fingerprint and set it on the part. If the card does not have it, a message says so and loading asks first, as today.
4. The entry's size, the header and the version stay as they are. The audio itself is not copied into the bank.
5. The warnings name the loss: "Wavetable files can't be kept", or the setting's name when one value is missed. When something still cannot be kept, the question adds that **Edit → Save As** keeps the whole patch.

**Not solved, on purpose:** a user preset's in-between value or its own arp pattern. The bank holds them, but a Tracker part
cannot (it is a factory preset plus settings), so fixing it means changing the project format. The warning stays.

| Compatibility | Result |
|---|---|
| Existing banks and the 10 Library banks | Unchanged; zeros mean "no files" |
| Projects and synth patches | Not touched |
| New bank read by `f92b542` or `9254890` | Loads, but plays the banks **without a warning**, as those builds do not know the field. v1.20.1 has no Library |
| Presets already saved with the warning | The reference was never stored. Save them again from the original part |

**Alternative (smaller):** item 5 only. Honest, but the files are still lost. Not recommended.

### Files, cost and tests

- `CraftyBanks.h`, `CraftyLibrary.cpp/.h`, `CraftyTables.cpp/.h`, `CraftyLibraryUi.cpp`. All main-loop code; no audio code.
- Estimates until built: ITC, DTC and heap +0; external RAM +0 to 100 bytes; flash about 1 KB.
- Tests: save and load with one, two and no files gives identical values; missing file; same fingerprint twice; an old bank reads the same; a new bank passes the `9254890` reader; damaged banks still refused; the 512 Library presets still exact. Then the mandatory suite and, in CI, the ARM, ITC and start-up checks.

## Hardware results of `9254890` (raw logs read, all four checksums valid)

The brief's figures are confirmed. Three points for the release gates:

- **SUB2 was loaded but almost silent.** One SUB2 part, 0.6 us a block on average over 9 minutes, against 28 us at most for the engine. That is far too little for a sounding voice, so the log does not show SUB2's cost while playing.
- **No synth patch load shows up during playback:** the main loop held audio 4 times, 0.2 us at most, where a patch load is timed in milliseconds. This gate is still open.
- The 1,713.6 us hold before playback is the same patch loader as before (`601cf377`: the earlier address plus the 144 bytes flash grew by).

The crash file has seven restart records, two more than on 22 Dec, and no fault. The build is not recorded in them.

## Targeted hardware test, after the fixes

1. Mutate screen: "Save As / Preset" sits inside its button.
2. A CRAFTY patch with a wavetable file: Save As gives no warning; loaded from the Library it sounds the same and shows the same file; again after a restart.
3. Diagnostic build: a synth patch loaded three times **while a pattern plays**, with SUB2 notes sounding. Raw logs.
4. MIDI clock in and out, when there is equipment.

## Decisions

1. Approve the Save As position fix?
2. Issue B: keep the wavetable reference (recommended), or wording only?
3. Later, after code review: one CI build and package.
