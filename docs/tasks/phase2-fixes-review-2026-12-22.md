# Phase 2 fixes: for ChatGPT's code review (22 Dec 2026)

Candidate: `9254890` on `fix/phase2-ui`, one commit on `f92b542`. Firmware not built; no CI run. Jamie approved TWP-070, 071,
072 and the labels for CRAFTY, SUB and JUNO; one CI build and one package after this review. No merge to main.
Diff: `git diff f92b542 9254890` (two firmware files, one test, one line in `mandatory_tests.sh`).

| Fix | What changed |
|---|---|
| TWP-070 | `MutState::amountText`; `mutShowAmount()` writes it and is the only place that shows the percentage |
| TWP-072 | `showPopup()` copies up to 47 characters per line into `popupText`, used by nothing else. The firmware has one popup: a newer one replaces the line pointers, and the text when it is also a copied one, so a draw always shows the newest message whole |
| TWP-071 | A section with no known word shows its `shortName`; before, it was blank |

## Checks

| Check | Result |
|---|---|
| New host test (`tools/perf/test_ui_text.py`), built from the firmware's own functions; text read after the stack is overwritten | Pass. **`f92b542` fails it**, for the label, the popups and the tiles |
| Percentage | Every value 0–100, both ends held, redraws |
| Popups | Copied then fixed text, copied then copied, two lines then one |
| Labels (SUB2, SUB, JUNO, REESE, DX7, CHIPTUNE, CRAFTY) | None blank; order, icons and existing labels unchanged |
| Preset workflow through the real editor functions | SUB2 128, SUB 13, JUNO 17, REESE 10, CRAFTY 192: listed, selected one by one, right name and value, right after re-entry; a saved patch follows them |
| `mandatory_tests.sh` | 19 run, 0 failed; DSP comparison PASS |
| Audio, synth, file manager and platform sources | Identical to `f92b542` |

**Not checked yet**
- `compare_arm.sh`, the firmware-compiler build, `startup_audit.sh --strict`, ITC and the memory figures: no ARM compiler in this session. Expected: ITC +0, external RAM about +104 bytes. The CI build runs them; CLAUDE.md asks for the ITC check before CI, so ChatGPT or Jamie must accept doing it in CI.
- Saving to and loading from the card: the synth library that does it is ARM only. The hardware session covers it.
- Engines in the prebuilt library (their labels cannot be listed on the host).

## TWP-071: the owner's observation does not match the blank tile alone

Jamie: the screens were clear on both SUB and SUB2. On `f92b542`, SUB's first tile already reads "Osc", and the Edit screen's
preset list works for both engines in the test. What is empty for both is the synth **Load** screen: it lists saved patch files
only, and only CRAFTY has a preset library there. That is the likely explanation; Jamie has not yet said which screen it was.
If it was Load, this fix makes the presets easier to find in Edit but **leaves the Load screen empty**. Listing built-in presets
there is new behaviour, outside this approval.

## Raw logs received (both records' checksums are valid)

- All figures in the brief are confirmed. Engines in the playback record: VA, CRAFTY, DX7. SUB2 did not run.
- **Correction:** the 1,546.5 us hold is a sample note started outside the audio interrupt. Holds from interrupts are counted (13,863), not timed, so it is not the sequencer's normal playback path, as the plan said.
- **Correction:** `TwistedCrash.txt` has five restart records, not four (v1.19.6, v1.20.0, three v1.20.1). None is a fault. Reason 2 is a reset asked for by software or a processor lock-up; the log cannot tell which, or which v1.20.1 build.
- TWP-067: one allocator call came from an interrupt (exception 16); the heap check stayed clean.

## Conditions carried into the package

MIDI clock in and out marked **untested**; no final stable release until both are verified. TWP-068 stays open; load a synth
patch during playback in the diagnostic session.

## Build and package (23 Dec 2026, after ChatGPT's review: PASS)

CI run 51208069592, branch `pkg/phase2-fixes-9254890` (`7df291c`: packaging only, firmware source exactly `9254890`). It closes
the first item under "Not checked yet". The run also built `f92b542` to compare the scans; nothing from that is packaged.

| Check | Result |
|---|---|
| ARM equivalence, firmware's compiler on an emulated Cortex-M7 | 0 differ: CRAFTY 350, JUNO 120, REESE 120, SUB 120, master section 72, sample voices 54 cases; soft clip 6,000 blocks. SUB2 is not in this set; its source is identical to `f92b542` |
| ITC, production | 127,816 of 131,064 B: **+0**. 160 flash functions called from ITC, the same as `f92b542`; **0 new, 0 with more callers** |
| ITC, diagnostic | 128,440 B: **+0**. 163, the same; **0 new, 0 with more callers** |
| Memory, production | DTC 353,032 B and OC 27,268 B: +0. External RAM +104 B (28,724 B free). Flash +144 B |
| Memory, diagnostic | External RAM +104 B (15,892 B free); DTC, OC +0 |
| Start-up safety, `--strict` | PASS |
| Mandatory tests | 20 run, 0 failed |
| Images | Both PASSED: crash recorder and fault vectors present; profiler in the diagnostic only; no benchmark runner |
| Clock, memory map, heap, stack, sample memory | As v1.20.1 |
| CRAFTY banks, SUB2 | 10 banks, 512 presets, 0 faults; 128 presets |
| Recovery v1.20.1 | Published file, recorded hash matches |

- Production SHA-256 `9799dd300846e7914bcdab30d075815bb8c89f5fa54eb78c4b40ae2d1ae735fb`
- Diagnostic SHA-256 `ddafaea55c56a10e34ad75ce4532cefe48dc2edd350838d894643249a0e55d5b`
- `6_SYMBOLS` holds the `.axf` of both images. The instructions say SUB2's factory presets are in Edit and that Load lists saved patches.
- The package was checked inside CI. It was not downloaded again here (this session's network does not allow it); the owner's copy is checked with `verify_package.py`.
- Still open: MIDI clock untested; TWP-068; saving and reloading a SUB2 preset on the unit.
