# TWP-F02 / TWP-F03 — CRAFTY preset library and Mutate (for independent review)

Branch: `feature/crafty-mutate` (it holds `feature/crafty-preset-library` too). The review of 11 Dec approved the bank
architecture and materialised storage; §5 lists what was built after it, and the results.

## 1. Shared patch representation (in the firmware; sound and code unchanged)
A CRAFTY part is PRESET (slot 0–191) plus one knob per value (an offset for continuous values, a choice for stepped
ones). `core/synth/engines/CraftyPatchModel.h` holds that mapping for the voice, the library, Mutate and the tools: the
voice's own `choiceCount`, `choiceValue` and `finalValue`, moved unchanged, plus their inverse (`knobFor`, `knobsFor`)
and `effectivePatch`.
- CraftySynthVoice.o from the firmware compiler: **383 of 383 functions identical to fd914ed's**, text/data/bss equal.
- `run_dsp_checks.sh fd914ed`: CRAFTY 5,782 cases bit-exact. `compare_arm.sh fd914ed`: overall PASS.
- Exactness: a target patch can be held exactly as PRESET + knobs when its stepped values equal the preset's or a
  choice's canonical value (stepped values are modulation destinations, so only an equal raw value sounds the same).
  Test: 56 of the 64 factory presets as INIT + knobs, rendered through the real voice, **56 of 56 bit-identical**
  with the preset slot itself. The other 8 use an arp-seq step pattern (6) or a non-canonical ARP RATE (2).

## 2. Preset banks (proposal for the loader)
- **SD layout:** `/Crafty/Banks/Library/NN <Category>.crbank` (the 512), `/Crafty/Banks/User/*.crbank` (Save As and
  imports). Export and import are file copies: a bank is a file, one preset is a one-entry bank file.
- **Format v1** (little-endian): header 64 B (`TWCB`, version 1, header 64, entry 144, count, bank id, name 32 B);
  entry 144 B = `cr_patch_t` (128 B, Crafty Synth's own) + preset id u32 + base slot u8 + category u8 + flags u16 +
  8 B reserved. No limit beyond 65,535 entries a file and any number of files.
- **Stable ids:** library `0x5447nnnn` (serial); user presets a random 32-bit id at save, unique in its bank.
- **Loading** (main loop, on the owner's action, never the audio interrupt): read one 144-byte entry, compute the
  knobs for its base slot (a factory preset, in the firmware) with `knobsFor`, and apply PRESET + all knobs as one
  batch (§4). The part then holds the sound itself, stored in the project as PRESET + knobs, as today: **no project
  format change**. A saved project plays the sound with the bank renamed, moved or missing. Old projects and preset
  ids 0–191 are untouched.
- **Memory:** one entry and one page of names (≤ 64 × 12 B) at a time, about 1 KB static. Free today: DTC 7,668 B,
  OC 5,500 B. No sample memory, no library in RAM.
- **Name:** the part's patch name becomes the preset's name. PRESET shows the base (INIT for the library).
- **Limit:** the arp-seq pattern is the base preset's, not a knob. Library presets have none (a validator rule). Save
  As keeps a pattern only when it equals the base's; otherwise it says the pattern is not kept. Adding pattern
  parameters later would change the project format (Jamie's approval).

## 3. The library (done)
`tools/crafty_library`: a deterministic generator (46 archetypes in 10 categories, seeded variation inside ranges
written for each idea, all original designs; a rebuild gives identical bytes), the validator, a host renderer (Crafty
Synth's own C engine) and a cost meter (firmware compiler, emulated Cortex-M7). Output in
`tools/crafty_library/library`: the 10 banks, `manifest.json` (id, name, archetype, metrics per preset) and
`report.txt`.

Every preset, rendered (one note, 1.5 s held, 7 s in all) and checked:
- range: a clean patch (`cr_patch_check`), exact as INIT + knobs (**512 of 512**), no arp-seq pattern;
- level: levelled by VOLUME to its category's loudness, peak ≤ −1 dBFS, not too quiet;
- DC ≤ 0.02, tuning ±20 cents (centre of the fundamental), low end for basses, attack per category;
- the note ends: −60 dB within the category's tail limit (release, delay, reverb); level growth ≤ 6 dB (resonance);
- near-duplicates (24-band spectrum and level curve) rejected;
- CPU: no preset's largest block above the costliest factory preset's (253,640 instructions): library maximum
  253,480, median per block 155k (factory 159k).

| Category | Presets | Skipped while choosing |
|---|---:|---|
| Reese and dark D&B basses | 80 | DC 6, near-duplicate 3, tuning 1 |
| Jungle and atmospheric basses | 48 | attack 6, near-duplicate 5 |
| Sub and deep basses | 48 | near-duplicate 20 |
| Neuro and distorted basses | 48 | DC 16, low end 2, near-duplicate 5 |
| UK Garage and Speed Garage | 64 | DC 2, near-duplicate 5, too quiet 16, tuning 1 |
| Pads and atmospheres | 64 | DC 1, near-duplicate 1, tuning 1 |
| Chords and stabs | 48 | DC 1, CPU 6, near-duplicate 2 |
| Leads | 32 | DC 6, near-duplicate 3, too quiet 1, tuning 1 |
| Plucks and arpeggios | 32 | DC 1, near-duplicate 8 |
| Experimental and FX | 48 | DC 1, near-duplicate 4, too quiet 1, tail 4 |
| **Total** | **512** | |

Audition: one MP3 per category (every preset, one note) for listening, sent to Jamie (not in git). The objective
checks catch faults; whether a sound is good is for the listening review. DSP-Lab is not needed: the tools are
self-contained and add nothing to the firmware.

## 4. Mutate (engine done and tested; the page is next)
`TwistedMutate.h` (any engine with 0–127 values; synth-specific tables) and `CraftyMutate.h` (CRAFTY's table, rules
and the page's session). It mutates the part's **effective** patch (PRESET + the owner's edits) and returns knobs for
the same PRESET, so every result is held exactly and Revert is bit-exact.
- Amount 0–100 % (default 25 %): about 1 + 25·a^1.2 continuous values move, chosen by weight among the values free to
  move; each move is at least one step, at most the value's largest step × a^0.8, inside its musical range (never
  pulling an extreme value in). Stepped values change with probability weight·a². Inactive values (an LFO with no
  destination, an effect that is off) are left alone; any amount above 0 changes something. Average values changed
  (default groups): 1 %: 1.4 · 15 %: 3.8 · 25 %: 6.1 · 50 %: 12.2 · 100 %: 15.0, with the step sizes growing.
- Groups (10, lockable): oscillators/wavetables, filter, amp envelope, filter envelope, LFOs/mod envelope, matrix,
  drive/character, effects, pitch/tuning, arp. **Pitch, arp and effects locked by default.**
- Rules: VOLUME and AMP EG never change (gain); a SPREAD chord stays (pitch), unison never becomes a chord;
  destinations only from a safe list and valid for their source (no pitch, level, arp, bank or reverb mode);
  release ≤ 2.2 s, delay feedback ≤ 90, reverb decay ≤ 110, resonance ≤ 100 (unless the patch already had more);
  distortion and OTT kept from both going hard.
- Session: Mutate (from the original, or cumulative from the last result), Keep, Revert, Undo (16 steps), Save As
  (the effective patch to a user bank). Random numbers and mutation run in the main loop only.

Tests (`mutate_test`): 576 parts (64 factory, 512 library) × 10 amounts × 7 group sets × 3 seeds: **0 failures**.
These cover 0 % identical, locked values unchanged, gain unchanged, every result exact as PRESET + knobs and a clean
patch, the rules, determinism, and session undo, revert (bit-exact) and keep.
Audio (`mutate_audio.py`): the 512 library presets at 25, 50 and 100 % (1,536 renders): no non-finite output, no
peak above 0 dBFS (highest −0.4), 2 marginal reverb tails (5.1 s against 5.0), 1 level swell, **DC above 0.02 in
43 / 118 / 129** (finding 1).

**Applying a result:** one batch (`Patch::startBatchUpdate`, all knobs, `finishBatchUpdate`) inside
`AudioNoInterrupts()`, so no audio block sees half a patch. To keep that hold short, CraftySynthVoice would keep its
preset's patch instead of copying it for each of the 82 values (bit-exact). The hold is to be measured on the
emulator before the page is built, given TWP-068. If it is too long: stage the values in the voice and swap them at
the next block's start.

**Page:** on a CRAFTY part: amount (encoder, 1 % steps), the 10 group locks, and screen buttons Mutate, Keep, Revert,
Undo, Save As, Cumulative, Exit; large, high-contrast text.

## Findings
1. **DC in CRAFTY.** Its oscillator modifiers add DC (HARD SYNC +0.020, PHASE MOD +0.015 at amount 40), and so do 11
   of the 64 factory presets (> 0.01; PWM LEAD 0.178, MIN REESE 0.133, MIN MOD 0.124). The engine has no DC blocker.
2. The arp-seq pattern is not a knob (§2).
3. Six rave stab designs cost more than any factory preset and were replaced; the library keeps three.

## 5. After the review (11 Dec): built and checked
**Banks on the SD card** (`CraftyBanks.h/.cpp`). Format v1 as §2, with a CRC-32 of all entries in the header's
reserved bytes. A bank is used only when all of it checks: header, size, CRC, and every entry a valid patch (magic,
version, terminated printable name, values in range, unused values 0, arp steps ≤ 16) on a factory base. Writes never
touch a bank in place: the new bank goes to `.tmp`, is read back and checked, the old one becomes `.bak`, the new one
takes its name, the `.bak` goes; `recover()` puts an interrupted write right (a `.tmp` is dropped; a missing or damaged
bank beside its `.bak` gets the `.bak` back). Banks hold at most 1,024 presets. Main loop only.
- Host test `bank_test` (the firmware's code on a mock SD card): the 10 library banks pass; 16 kinds of damage are
  each refused for their reason and never written over; Save As, export and copy work; **power lost at every step of
  a write (13 points, with and without an existing bank): after `recover()` the bank is always the old one or the new
  one, never damaged, nothing left behind.** Offline validator: `bank_check.py` (0 faults on the 512).
- The library was regenerated: the same 512 sounds byte for byte (values, patterns, bases), names limited to 11
  characters (88 had 12, which the firmware's `cr_patch_check` cuts), CRC set. Deterministic.

**Load screen, CRAFTY part:** button 0 *Library*. Banks (library, then yours) in columns 1–4, presets in 6–7;
Bank −/+ (buttons 1/2 and ←/→), *Export* (button 3: the highlighted preset as a one-preset bank in
`Crafty/Banks/Export`), Preview (4/5), Cancel (6: the sound before the Load screen), Load (7). Scrolling plays each
preset (staged load). **Recall check:** the entry that is the part's current sound is marked `=` and selected, so a
project reloaded with a library preset shows it. **Import:** banks copied into `Crafty/Banks/Import` are checked when
the library opens, copied into your banks, and the original moved to `Import/Imported`; a damaged one is refused and
named. A preset that cannot load exactly (another arp pattern, unreachable values) plays as a preview but loads only
after *Yes* on a question saying what is not kept.

**Mutate page** (Edit Patch, button 3, on a CRAFTY part): Mutate with its amount under it (encoder, 1–100 %, default
25), Undo (16 steps), Revert, Keep, Save As (into `My Presets.crbank`), Locks (the 10 groups and Cumulative/From
Start, in a list: Lock/Unlock, Done), Random (the classic one, Shift keeps tables), Back. Each result is applied as one
staged update. Save As picks the best factory base; when the sound cannot be kept exactly (an arp pattern a factory
base does not have, wavetable files) it asks first and saves what a load gives back.

**Applying a patch.** `applyToPart`: PRESET, 82 knobs and the table files in one batch, inside
`craftyBeginStagedUpdate()`/`craftyCommitStagedUpdate()`, so every voice takes the whole patch at its next audio block
(`stage_test`: 576 patches, none played before the commit, all identical to a value-by-value load). The audio
interrupt is still held off while the values are handed over (the voices only record them). Its length on hardware
shows in TwistedPerf.txt's late callbacks and largest interval: the owner check loads and mutates while playing.

**Memory and checks** (local build, firmware compiler): ITC 127,816 B (**+0**), DTC +32 B, external RAM +9.2 KB
(Mutate's tables and history, the browser's state; no change to sample memory or the heap), flash +23 KB. Mutate's
tables moved to external RAM (results byte-identical). `compare_arm.sh fd914ed`: PASS, 0 differing cases (crafty
0/350, juno, reese, sub, graph, voice); `run_dsp_checks.sh`: CRAFTY 5,782 cases bit-exact.

**DC (review: restrict, verify the full range).** Mutate's rules (§4) keep modifiers from coming in and let DC-prone
ones only fall. Full range, 13,824 results: 2 still exceed the hard bound, both from factory presets that start with
DC (preset 23: 0.126 → 0.147; 13: 0.058 → 0.102). Library at 25/50/100 %: DC > 0.02 in 10/8/13 of 512 (was 43/118/129
before the rules). **Proposal for Jamie:** an optional DC blocker on CRAFTY's output (a 1-pole 5 Hz high-pass, a
global setting, off by default, bit-exact when off). Not built.

**For the owner check (with the integrated candidate):** copy `tools/crafty_library/library/Banks/*` to
`Crafty/Banks/Library` on the card; load presets while a pattern plays; save, reload the project and see the `=` mark;
Save As, Export, Import; Mutate at several amounts while playing; raw TwistedPerf.txt and TwistedCrash.txt.
