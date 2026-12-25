# CRAFTY corrections TWP-073, 074 and 075: combined review (23 Dec 2026)

For ChatGPT's independent code review. Replaces the earlier notes on `9f85409`.
Candidate: **`fc60c05`** on `fix/phase2-crafty`, two commits on `9254890`: `9f85409` (TWP-073, 074) and `fc60c05` (TWP-075).
**No firmware build and no CI run.** Diff: `git diff 9254890 fc60c05`.

## TWP-073: Save As label

It was centred at x = 400, the line between buttons 4 and 5. It is now at 450, the middle of button 5. One line; nothing else
moves. Test: every CRAFTY label lies inside its button in both screen fonts. `9254890` fails it.

## TWP-074: wavetable files in library presets

For each of Table 1 and Table 2 a preset now keeps the file's **full path** inside `/Crafty/Wavetables`, its **size** and a
**content mark** (CRC-32). The card's own file numbers are never stored.

| Safeguard asked for | How |
|---|---|
| Version 1 banks | Read as before. A bank stays version 1, same layout, unless a preset in it has a wavetable file |
| Explicit version | Header version **2**, 512-byte entries: version 1's 144 bytes plus two 184-byte references |
| Identity across cards | Path, size and content must all match; the number is looked up afresh on each card |
| Moved | A file of the same name with the same content is used, and the screen says "moved" |
| Ambiguous | Several such copies: "in several folders"; asks, then plays the first |
| Replaced | Another file at that path: "changed"; asks, then plays that file |
| Missing, or not listed yet after start-up | Says so; asks, then plays the preset's bank |
| Exact recall | 576 parts (every factory preset, every pairing of none, file 1, file 2) saved, written, read and loaded: same values, pattern and files |
| Warnings for what a part cannot hold | Kept; they now name the setting |
| Safe saving | Same steps: temporary file, read back, checked, swapped. Power cut at every step, version 1 to 2 included: old bank or new bank, never damaged |
| Tools | `bank_check.py` checks both versions; `--wavetables=FOLDER` also checks the files. Import and Export carry the references |

## TWP-075: "Bank has a damaged preset" on Save As

**Cause.** A modulation slot aimed at its own source (LFO 1 to LFO 1 Rate, say) can be set on the screen. The engine turns it
into "no target" as it is set (`cr_synth_param`). Save As wrote the slot as set, and the bank's entry check rightly refuses that.

**Fix.** In `makeEntry()`, on the copy being saved, such a slot is written as "no target". 10 lines in `CraftyLibrary.cpp`.
The bank's checks are unchanged.

| Asked for | Result |
|---|---|
| The sound is preserved | All 20 self-aimed routings on all 64 factory presets (1,280), and all eight slots at once on all 64: the engine's output before saving and after reloading is **bit-identical**. Two notes, with wheel, expression and aftertouch moving |
| The comparison can hear a routing | Control: removing a working routing to pitch, volume or cutoff changes the output for all 8 sources (24 of 24) |
| The live patch is not modified | Every value of the part is the same after Save As |
| Valid routings are not changed | All 596 saved and reloaded with the same target; no other value moves |
| Saves and reloads without the false error | Yes, with no warning. **With the fix removed, the test gives "Bank has a damaged preset"** |
| Damaged and invalid banks still refused | A bank that holds a self-aimed slot is refused (bad CRC, or bad entry with the CRC corrected) and never written over; so are all 16 version 1 and 11 version 2 kinds of damage |

What the owner sees: the reloaded preset shows the slot as "no target", not the setting that did nothing. For such a part the
Library does not show the "=" mark beside its saved preset.

## Compatibility and rollback

- **My Presets becomes version 2** with the first preset that has a wavetable file. `f92b542` and `9254890` then refuse the **whole bank**, older presets included. Their reader, compiled from `9254890`, was tested: it reads nothing from the bank and does not write over it. v1.20.1 has no Library.
- **Before installing:** copy `/Crafty/Banks/User/My Presets.crbank` from the card to the computer.
- **To go back:** install the older firmware and put that copy back. Presets saved since are only in the version 2 bank: keep it too.
- Projects and synth patches are not affected in either direction.
- **Rare:** power fails between the swap and removing the old copy, **and** the card is next opened in `f92b542` or `9254890`. That firmware puts the old bank back and the newest preset is lost. The new firmware keeps it.

## The content mark: what it does not prove

- Up to 8 KB the whole file is read. Above that, 16 blocks of 512 bytes spread evenly from first to last: reading 2 MB on each step through the Library would hold up sample streaming.
- So a changed file passes as unchanged only if its path, its size **and** all 8 KB of samples are the same. A small edit between the sampled blocks is not seen.
- CRC-32 finds accidental differences. It is not protection against a file made to deceive.
- Renamed files count as missing: only the same file name is searched for, in at most 64 files. Paths over 167 characters cannot be kept; Save As says "path too long".

## Checks

| Check | Result |
|---|---|
| `mandatory_tests.sh` on `fc60c05` | 20 run, 0 failed. The ARM comparison is not among them here |
| CRAFTY voice, DSP, audio, file manager and platform sources | Identical to `9254890` |
| Project format, sample memory, heap | Not touched |
| 10 library banks, 512 presets | Unchanged, 0 faults |

**Left for the build** (no ARM compiler here): ARM comparison, ITC scans, start-up audit, sizes, image checks. Expected: ITC and DTC +0;
external RAM about +0.6 KB (28.7 KB free in production, 15.9 KB in the diagnostic build); up to about 2 KB more stack while saving (9.3 of 20 KB used so far).
**Only hardware can show:** the time to read the marks on a real card, and that "Edit > Save As keeps all", which the question on
Save As says, is true. That is from reading the code.

## Hardware test, after a build

1. Copy My Presets to the computer first.
2. Mutate screen: "Save As / Preset" sits inside button 5.
3. CRAFTY part with a wavetable file: Mutate, Save As gives no warning. Loaded from the Library: same sound, same file shown. Again after a restart.
4. Rename that wavetable on the computer: the Library says "not on the card" and asks. Put the name back: it loads exactly.
5. Aim LFO 1 at LFO 1 Rate, Save As: it saves, reloads and sounds the same.
6. Diagnostic build: step through Library presets with wavetables while a pattern plays and listen for gaps; load a synth patch during playback with SUB2 notes sounding. Raw logs.

Unchanged: MIDI clock untested; TWP-068 open; no stable release and no merge to main.

## Build and package (23 Dec 2026, after ChatGPT's review of `fc60c05`: PASS)

CI run **51398627006**, branch `pkg/phase2-crafty-fc60c05` (`958ae0f`: packaging only, firmware source exactly `fc60c05`).
Compared with `9254890`, the build accepted on hardware. The run is green, but **the stack result needs ChatGPT's judgement** (point 1 below).

| Check | Result |
|---|---|
| ARM equivalence, firmware's compiler on an emulated Cortex-M7 | 0 differ: CRAFTY 350, JUNO 120, REESE 120, SUB 120, master section 72, sample voices 54 cases; soft clip 6,000 blocks. SUB2 is not in this set; its source is identical |
| ITC, production | 127,816 of 131,064 B: **+0**. 160 flash functions called from ITC, as before; **0 new, 0 with more callers** |
| ITC, diagnostic | 128,440 B: **+0**. 163 flash functions called from ITC, as before; **0 new, 0 with more callers** (checked after the build, point 2) |
| Memory, production | DTC 353,032 B, OC 27,268 B: +0. External RAM +576 B (28,148 B free). Flash +2,968 B |
| Memory, diagnostic | DTC, OC +0; flash +2,984 B. External RAM +576 B (15,316 B free) |
| Start-up safety, `--strict` | PASS |
| Mandatory tests | 21 run, 0 failed |
| Images | Both PASSED: crash recorder and fault vectors; profiler in the diagnostic only; no benchmark runner |
| Sample memory, heap, stack size, clock, memory map | As v1.20.1 |
| Sound engines, audio, project format, sample handling, file manager, platform | Sources identical to `9254890`; the package script refuses anything else |
| CRAFTY library, SUB2 | 10 banks, 512 presets, 0 faults; 128 presets |
| Recovery v1.20.1 | Published file, recorded hash matches |

**1. The new stack check failed its own limit.** The limit, 6 KB for the deepest chain of direct calls, was Claude's guess, set
before the run. `9254890` is over it too.

| | `9254890` | `fc60c05` |
|---|---|---|
| Deepest chain of direct calls (Library, Load, screen redraw) | 6,488 B | 7,272 B (**+784**) |
| Bank writing, `replace()` | 680 B | 1,072 B (+392) |
| Deepest function that uses the card, `importBanks()` | 2,512 B | 2,512 B |

The most measured on the Tracker+ is 9,341 of 20,480 B. Adding the whole new chain on top of that, which counts much of it
twice, gives 16,613 B. The chain does not follow calls through a pointer (the file system). The diagnostic log will give the real figure.

**2. The diagnostic call scan, done after the build: clean.** The failed limit had ended that step early. It was run here on the
`.axf` files of the two packages Jamie downloaded, with the same scripts and another disassembler (capstone). No build was made.
- The method gives the build's own production figures exactly: 160 calls, 774 ITC functions, stack 6,488 and 7,272 B.
- Diagnostic: 163 calls before and after, 0 new; 777 ITC functions, none added, removed, resized or moved. Only the 8-byte jump stubs to flash are in another order. Its stack figures are the same as production's.
- Not repeated for the diagnostic image: how much of ITC interrupts can reach.

- Production SHA-256 `aa91005ea9e2d64cac7b7d10d2c47ff7c639d06b58ff078f96c06b0b139263ee`
- Diagnostic SHA-256 `bf23e57675e5a9f4f762a529e0753a5d3f35ec2cc41d07b73e809c93c268fbd7`
- `INSTRUCTIONS.html` has the preset bank backup (step 2), the downgrade steps (section D), recovery to v1.20.1 and the hardware checklist, with three separately timed runs: SUB2 CPU, patch loading, and stepping through wavetable presets (card reading).
- Jamie's downloaded zip matches the CI artifact's SHA-256 (`c25e07a0…`), and all 20 files match the manifest.
- Still open: MIDI clock untested; TWP-068; everything in the hardware checklist.
