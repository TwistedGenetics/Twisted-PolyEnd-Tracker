# Phase 2 — integrated feature candidate (for independent review)

Branch `feature/phase2-candidate`: `936c260` (fd914ed's firmware, docs only on top) with three merges, no other change:
| Feature | Branch, head | Document |
|---|---|---|
| TWP-F01 NOTE + screen-button shortcuts (octave, root key) | `feature/keyboard-shortcuts` f438d42 | review of 11 Dec (provisionally accepted) |
| TWP-F02/F03 CRAFTY library, SD banks, Mutate | `feature/crafty-mutate` 5f1f57d | `phase2-crafty-library-mutate-2026-12-11.md` §5 |
| TWP-F04/F05 SUB2 and its 128 presets | `feature/sub-engine-v2` 0a8fd07 | `phase2-sub2-results-2026-12-11.md` |

The production candidate (fd914ed, `pkg/production-fd914ed`) and main are untouched; nothing is merged into them.

## Memory (local build, firmware compiler; Tracker+ against fd914ed)
| Region | fd914ed | Candidate | Change |
|---|---|---|---|
| **ITC** | 127,816 | 127,816 | **+0** |
| DTC | 352,732 | 353,028 | +296 (F01 48, CRAFTY 32, SUB2 216) |
| OC | 27,268 | 27,268 | +0 |
| External RAM | 67,070,440 | 67,079,680 | +9,240 (Mutate and the browser; sample memory and heap unchanged) |
| Flash | 2,324,556 | 2,399,508 | +74,952 |
ITC hot and cold scans: the same as fd914ed (no new call from ITC code into flash). `make all` builds (Tracker,
Tracker+, Mini). Clock 720 MHz unchanged.

## Checks (on this tree)
- `startup_audit.sh --strict` (IR-013), Tracker+ and Mini: PASS. (The first CI run, 48872365889, stopped here: the
  Mutate page's state had a static constructor writing external RAM; it is now built on first use, 82534af.)
- Diagnostic Tracker+ build (`TWISTED_PERF`, no runner): builds.
- `mandatory_tests.sh`: 19 run, 0 failed.
- `compare_arm.sh fd914ed`: PASS, 0 differing cases (crafty 0/350, juno 0/120, reese 0/120, sub 0/120, graph 0/72, voice 0/54,
  softclip 0/6000).
- `run_dsp_checks.sh fd914ed`: PASS (CRAFTY 5,782 cases bit-exact; JUNO, REESE, SUB bit-exact).
- Host tests: `bank_test` PASSED (damage, power cut at every write step), `bank_check.py` 0 faults on 512,
  `mutate_test` PASSED and its results byte-identical after the table move, `stage_test` 0 differences,
  SUB2 measurements (`sub2_assess/run.sh`) and cost (`run_cost.sh`) as in the SUB2 document.

## Owner check (one package, built on a pkg/* branch from the reviewed commit)
SD card: copy `tools/crafty_library/library/Banks/*.crbank` to `/Crafty/Banks/Library/`.
1. F01: in a pattern, open the NOTE popup: octave and root key with the screen buttons; notes as before.
2. CRAFTY Library (Load on a CRAFTY part, button 0): browse banks while a pattern plays, Load, save the project,
   reload it: the preset is marked `=`. Export a preset, copy the file into `/Crafty/Banks/Import/`, open the library:
   imported. Cancel returns the sound before.
3. Mutate (Edit Patch, button 3 on a CRAFTY part): Mutate at 10, 25, 60, 100 % while playing; Undo, Revert, Keep, Locks,
   Save As (then find it in My Presets).
4. SUB2 (model after DX7): play the 128 presets; repeated notes on Punchy Jungle and 808; an old project with SUB
   sounds as before.
5. CPU run as before (same projects, same order, `crafty_stages` off), plus one pattern with SUB2 and one mutating
   CRAFTY. Send the raw `/TwistedPerf.txt` and `/TwistedCrash.txt`. Late callbacks and the largest interval show whether
   applying a patch holds the audio interrupt off too long.

## Open for review / Jamie
1. CRAFTY DC: 2 of 13,824 full-range Mutate results exceed the hard bound (from factory presets that start with DC).
   Proposal: an optional DC blocker, off by default (Jamie's approval). Not built.
2. SUB2's worst case costs 70.7k instructions per block (estimate was 49.4k); the presets 20k–59.7k.
3. SUB2's fade before a fresh start is 1.45 ms (proposal 1 ms); pitch envelope and Punch times are time constants.
