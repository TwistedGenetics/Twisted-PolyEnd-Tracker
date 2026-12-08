# Hardware Test Plan and Readiness (review 05)

> **2026-12-08: Build A PASSED on the owner's Tracker+** (first hardware validation of the programme). Next: **Build B** `TrackerPlus_DIAG_d3eacc3.ptf` (CI run 48180727669, artifact `start-check-package-build-B`), then **Build C** `TrackerPlus_PERF_64fcf32.ptf` (CI run 48182254683, artifact `hardware-test-package`). Details and hashes: REVIEW_09_STATUS.md.
>
> **Review 07 (2026-12-08): Build A is approved for controlled owner testing.** Firmware `TrackerPlus_BOOT_7d78123.ptf`, SHA-256 `b2649ff69c0c7f30b1c9eadc2e9117429a3c9c7a18cd2f69f150c4980b3f9919`. **Recommended package: CI run 48171851153** (artifact `start-check-package-build-A`): the same firmware, with recovery instructions that keep only the recovery firmware in `/Firmware`. Builds B and C are not approved. Details: REVIEW_07_STATUS.md.
>
> **Review 06 (2026-12-08):** still suspended. The sequence is **Build A → B → C**, one at a time, each needing the reviewer's clearance, the owner's own action and a successful result. Build A's package and all six pre-flash checks are in **REVIEW_06_PREFLIGHT.md**. No earlier profiling firmware may be flashed.
>
> **SUSPENDED (IR-013, 2026-12-08).** The package below (`edea604`) **did not start** on the owner's Tracker+ and must not be used. No firmware from this programme is to be flashed until independent review of **IR-013_STARTUP_FAILURE.md**. The proposed replacement builds and their order are in section 8 of that document.

**Status: suspended.** The first attempt failed at start-up, before the smoke test could run. v1.20.1 was restored with the reset button.

The owner's steps are the printable `INSTRUCTIONS.html` in the package (numbered steps). This page records the package, the review 03 checks and what is still unproven.

## Package

`hardware-test-package` artifact of CI run **47082449547** (`perf/p6-bench-automation`, commit `edea604`). It replaces the review 04 package (`a89491c`), which should not be used.

| Item | File | SHA-256 |
|---|---|---|
| Diagnostic firmware (Tracker+ only) | `TrackerPlus_PERF_edea604.ptf` | `afef11af11f14e330142a12f6928e2b6c25647f1996119b920b572770d1e85ae` |
| Recovery firmware (v1.20.1) | `TrackerPlus_Twisted_1.20.1.ptf` | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` |
| Card files (smoke test only) | `3_SD_CARD/Firmware` (both firmware files), `3_SD_CARD/PerfBench` (`SMOKE.txt`, 26 samples) | in `MANIFEST.sha256` |
| Full plan, kept off the card | `5_FULL_RUN_ONLY_AFTER_SMOKE_PASSED/PerfBench/RUN.txt` | in `MANIFEST.sha256` |
| Tools | `verify_package.py`, `analyze_perf.py`, `analyze_loopback.py` | in `MANIFEST.sha256` |

CI checked the finished package with its own `verify_package.py` (36 package files and 29 card files, 0 problems). CI fails the package if `RUN.txt` is in the card folder.

The diagnostic build also carries the P2 scratch-buffer watch and the P5 stream-gap timing, so one hardware run answers those too. It contains **no** optimisation candidate: it measures the baseline.

## Smoke-only configuration (review 04)

- The card as supplied can only run the smoke test (3 runs of 20 s).
- The full plan starts only if the owner copies `RUN.txt` to the card afterwards, **and** the card holds a smoke pass written by this same firmware build, **and** no smoke failure is recorded.
- If both trigger files are on the card, the smoke test runs and the full plan is renamed `RUN_HELD.txt`. It does not start after a power cycle.

## Runner safety tests (review 04)

Host tests of the runner's logic with a mock card and mock firmware: `tools/perf/test_bench_runner.cpp`, **248 checks, 0 failed** in CI run 47082449547 (also under AddressSanitizer and UndefinedBehaviorSanitizer).

| Review 04 asked for | Test group | Result |
|---|---|---|
| Existing project protection | 02 | Pass |
| Smoke-test gating | 03 | Pass |
| Cancellation during every processing state | 04 (all 11 states) | Pass |
| Failed project creation | 05 | Pass |
| SD card write failures | 06 | Pass |
| Interrupted report writes | 07 | Pass |
| Recovery firmware validation | 08 | Pass |
| Unexpected restart | 09 | Pass |
| Original project restoration | 10 | Pass |
| Report flushing | 11 | Pass |
| Failed and skipped benchmark accounting | 12 | Pass |

Skipped, interrupted and not-written runs are separate results and are never counted as successful (TWP-044). Ten deliberate faults put into the runner were each caught by the tests.

These tests prove the decisions, not the hardware: the mock stands in for the real file manager, sequencer and keys.

## Review 03 checks

| Check asked for | Response | Evidence | Register |
|---|---|---|---|
| Project paths and overwrite protection | Writes only under `/PerfBench` and `Projects/PerfBench`; the projects folder must be absent or carry the runner's marker file | Code (`TwistedBench.cpp`: `kProjectsPath`, `kMarkerPath`, `claimFolder`) | TWP-037 |
| Owner projects cannot be modified or deleted | No save or delete outside those folders; refuses to start over unsaved changes; reopens the owner's project at the end | Code review; `RunLog.txt` on hardware | TWP-037 |
| Recovery firmware integrity | CI hash check; hash check of the card copy on the computer; SHA-256 computed on the unit before anything runs | CI log; SHA code tested against `sha256sum` | TWP-038 |
| SHA-256 verification before flashing | Required step 5 of the instructions: `verify_package.py --card` must end "ALL OK - safe to flash" | Tool tested on good and damaged copies | TWP-038 |
| Short smoke-test mode first | `SMOKE.txt`: 3 runs of 20 s, about 3 minutes; the full plan needs `SMOKE_PASSED.txt` | Code | TWP-039 |
| Safe cancellation | Press Play: finishes the current file, flushes, reopens the owner's project, says when it is safe | Code; **key handling untested on hardware** | TWP-039 |
| Reports flushed before the card is removed | Every run's report must be on the card before the next run; the final message appears only when nothing is pending | Code | TWP-039 |
| Power down before removing the card | Instructions, every place the card comes out; the on-screen message says "Switch OFF, then take card" | Instructions | TWP-039 |
| Crash evidence preserved | `STATE.txt` notes the run in progress; a restart is logged with the crash-file size; `TwistedCrash.txt` is append-only; the runner stops after 3 restarts | Code | TWP-040 |

## What is still unproven (needs the smoke test)

1. The runner has never run on a Tracker. It drives the file manager and sequencer the way the Project screen does, but that is by code reading only.
2. Whether pressing Play reaches the sequencer while the runner's message is on screen.
3. How long the project builds really take (the 60 s streaming samples are the slow part; they are only needed for the full run).
4. On-card behaviour of the report writer (rewrite at offset, read-back).

The smoke test exists to find these with 3 minutes of exposure before the 80-minute run.

## What the results cover

| Evidence | Covers |
|---|---|
| `TwistedPerf.txt` (valid records only, `analyze_perf.py`) | B01–B08 and E01–E12 baseline figures; per-engine CPU; profiler cost on target; heap and stack low points |
| Deadline counters in every record | Real-time integrity (IR-012) |
| L01 recording and `analyze_loopback.py` | Continuity of the real output (IR-012) |
| Listening notes | Owner judgement |
| `RunLog.txt`, `TwistedCrash.txt` | That the runner worked; any restart |
