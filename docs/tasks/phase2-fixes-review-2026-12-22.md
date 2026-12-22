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
