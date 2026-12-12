# Phase 2 — review of f6e931a: final checks and the owner package (for independent review)

Instruction: TASK.md of 12 Dec (f6e931a provisionally accepted; SUB2 as built, ADAA kept). Branch
`feature/phase2-candidate`; fd914ed, `pkg/production-fd914ed` and main untouched.

## Changes (`a8aca72`)
1. **Mutate 0–100 %.** The amount now reaches 0 % (no value moves; nothing to measure).
2. **Exact restore.** Mutate applied every result with the table files set to 0, so on a part playing wavetable files
   Undo and Revert did not give the patch back. The page now keeps the part's preset and table-file values exactly as
   they were when it opened (`applyOnStart`); knobs as before (bit-exact, `mutate_test`). Library **Cancel** uses the
   stock revert (the workspace copy, autosaved every 10 s): on entering Load, a CRAFTY part changed since the last
   autosave is written to the workspace first, so Cancel restores exactly the sound before. (The stock Load screen of
   the other synths keeps the stock behaviour: an edit less than 10 s old is lost on Cancel. Not changed here.)
3. **DC.** A Mutate result is taken only if its DC is at most the larger of the starting point's and 0.02 (the
   library's limit); otherwise the next draw, up to 4, then nothing changes ("DC would rise: try again"). The DC is
   measured as `mutate_dc.py` measures it (one note, 1 s, `CraftyDc.h`), in the main loop on a free CRAFTY instance
   of the pool, which is set up again before it is given back (`craftyMeasureDc`). With all four instances in use
   (four CRAFTY parts) Mutate changes nothing and says so. No DC blocker.
   Cost (estimate, QEMU, firmware compiler, the 64 factory presets): 24–94 M instructions a measurement (mean 54 M),
   plus 12 M to set the instance up again: about 0.1 s a Mutate at 720 MHz, more under audio load; the first Mutate
   of a session also measures the start. The audio interrupt is not held; the freeze watch is 10 s.

## Checks (on `a8aca72`)
| Check | Result |
|---|---|
| Guarded sweep (576 parts × 24 results, as the page runs it) | 13,815 taken, 9 refused; `mutate_dc.py --guarded`: **0 past max(original, 0.02)** (was 127 past max(1.1×original, 0.02)+0.003, hard bound FAIL on preset 23); its own measure agrees with the check's to 6.6e-8 |
| Firmware compiler vs host DC measure (64 factory presets) | 63 within 1e-4; preset 31: 0.070 vs 0.066 |
| `mutate_test` | PASSED; unguarded results byte-identical to f6e931a's |
| `recall_test` (new) | 512 library presets recalled exactly from PRESET + knobs with no banks and no user area; every knob whole, −127..127 |
| `bank_check.py` | 10 banks, 512 presets, 0 faults · SUB2: 128 presets |
| Project format | CRAFTY parameters unchanged; SUB2 appended after DX7; SUB, file manager and project structures unchanged since fd914ed |
| `compare_arm.sh fd914ed` | PASS, 0 differing cases (crafty 0/350, juno, reese, sub 0/120, graph 0/72, voice 0/54, softclip 0/6000) |
| `run_dsp_checks.sh fd914ed` | PASS (CRAFTY 5,782 cases bit-exact) |
| `stage_test`, `bank_test` | 0 played early, 0 differ; PASSED (13 power cuts) |
| `startup_audit.sh --strict` (IR-013) | PASS, Tracker+ and Mini (Tracker, Tracker+, Mini build) |
| `mandatory_tests.sh` | 19 run, 0 failed |
| ITC hot / cold scans | the same as f6e931a (no new call from ITC into flash) |

Memory (local build, Tracker+, against f6e931a): ITC 127,816 (**+0**), DTC 353,028 (+0), OC 27,268 (+0), external RAM
67,080,036 (+356: the session's start values and DC), flash 2,401,420 (+1,912).

## Interrupt holds during staged patch application
Unchanged in kind: `applyToPart` / `applyOnStart` hand over the preset, 82 values and 2 table files with the audio
interrupt held off; the voices only record them (`stage_test`). The diagnostic build reports, per window, the longest
hold and its caller (`audio_irq_off`). The owner check loads library presets (step 9) and mutates (step 10) each in a
playback session of its own, so those windows' longest holds are these hand-overs (caller symbolicated with
`tools/symbolicate`). The DC measurement does not hold the interrupt.

## Owner package
Built by CI from this candidate on a `pkg/*` branch (packaging commits only): see the next section once the run is in.
