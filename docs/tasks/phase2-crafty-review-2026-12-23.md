# CRAFTY final corrections: for ChatGPT's code review (23 Dec 2026)

Candidate: `9f85409` on `fix/phase2-crafty`, one commit on `9254890`. Not built; no CI run. Diff: `git diff 9254890 9f85409`.

## What changed

**TWP-073, Save As label:** centred in button 5 (x = 450). One line.

**TWP-074, wavetable files in library presets.** A preset now keeps, for each of Table 1 and Table 2, the file's **full path**
inside `/Crafty/Wavetables`, its **size**, and a **content mark** (CRC-32). The card's own file numbers are never stored.

| Your safeguard | How |
|---|---|
| Version 1 banks | Read as before. A bank is written as version 1, the same layout as before, unless a preset in it has a wavetable file |
| Explicit version | Header version **2**, 512-byte entries: the 144 bytes of version 1 plus two 184-byte references. `9254890`'s own reader, compiled from its commit, refuses such a bank ("Not a CRAFTY bank"), reads nothing from it and does not write over it |
| Identity across cards | Path, size and content must all match. The number is looked up afresh on each card |
| Moved | Not at its path: files of the same name are checked. One with the same content is used, and the screen says "moved" |
| Ambiguous | Several such copies: "in several folders"; asks before loading, then plays the first |
| Replaced | Another file at that path: "changed"; asks, then plays that file |
| Missing, or not listed yet after start-up | Says so; asks, then plays the preset's bank |
| Exact recall | 576 parts (every factory preset with every pairing of none, file 1, file 2) saved, written, read, loaded: same values, pattern and files, no warning |
| Other warnings | Kept, and now name the setting when one is lost ("TYPE can't be kept") |
| Safe saving | The same code: temporary file, read back and checked, then swapped. Power cut at every step, version 1 to 2 included: old bank or new bank, never damaged |
| Tools | `bank_check.py` checks both versions; `--wavetables=FOLDER` also checks the files. Import and Export carry the references |

## Limits to accept or reject

1. **The content mark samples large files.** Up to 8 KB the whole file is read; above that, 16 blocks of 512 bytes spread from first to last. A 2 MB read on each step through the Library would hold up sample streaming. A different file with the same path, the same size **and** the same 8 KB of samples would pass as unchanged.
2. **Renamed files count as missing.** Only the same file name is searched for, 64 files at most.
3. **Paths over 167 characters** cannot be kept; Save As says "path too long".
4. **My Presets becomes version 2 with the first such preset**, so `f92b542` and `9254890` then refuse the whole bank, its older presets included. v1.20.1 has no Library. Going back needs a copy of the bank from before.
5. If power fails in the moment between the swap and removing the old copy, and the card is then opened in `9254890`, that firmware restores the old bank and the newest preset is lost. The new firmware keeps it.
6. The question on Save As says "Edit > Save As keeps all". That is from reading the code, not a hardware test.

## Checks

| Check | Result |
|---|---|
| `mandatory_tests.sh` on `9f85409` | 20 run, 0 failed (new: `run_bank_tests.sh`; the ARM comparison is not included here) |
| Bank tests | 16 kinds of version 1 damage and 11 of version 2 refused, nothing written over; 10 library banks and 512 presets unchanged |
| Screen texts | Every label inside its button and every warning on the screen, in both fonts. `9254890` fails the label check |
| CRAFTY voice, DSP, audio, file manager, platform sources | Identical to `9254890` |
| Project format, sample memory, heap | Not touched |

**Not checked yet** (no ARM compiler here): ARM comparison, ITC, start-up audit, sizes. Expected: ITC, DTC +0; external RAM
about +0.6 KB (28.7 KB free in production, 15.9 KB in the diagnostic build); up to about 2 KB more stack while saving
(9.3 KB of 20 KB used so far). Time to read the marks on a real card is not measured.

## Found on the way, not changed: TWP-075

A CRAFTY part with a modulation slot aimed at its own source (LFO 1 to LFO 1 Rate, say) cannot be saved to the Library: the
bank check refuses it as "Bank has a damaged preset". The bank itself is unharmed. The engine plays such a slot as "no
target", so saving it that way would sound the same. In `9254890` too. Proposed: one small change in `makeEntry()`, if approved.

## Hardware test, after a build

1. Mutate screen: "Save As / Preset" sits inside button 5.
2. CRAFTY part with a wavetable file: Mutate, Save As gives no warning. Load it from the Library: same sound, same file shown. Again after a restart.
3. Rename that wavetable on the computer: the Library says "not on the card" and asks. Put the name back: loads exactly.
4. Diagnostic build: step through Library presets with wavetables while a pattern plays, listen for gaps; load a synth patch during playback with SUB2 notes sounding. Raw logs.
