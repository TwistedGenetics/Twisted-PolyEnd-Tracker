# Hardware Test Plan and Readiness (review 03)

**Status: ready for a controlled owner smoke test. Not yet run on any Tracker.** No result from it is a performance improvement; it measures the baseline.

The owner's steps are the printable `INSTRUCTIONS.html` in the package (19 numbered steps). This page records the package, the review 03 checks and what is still unproven.

## Package

`hardware-test-package` artifact of CI run **47012657899** (`perf/p6-bench-automation`, commit `a89491c`).

| Item | File | SHA-256 |
|---|---|---|
| Diagnostic firmware (Tracker+ only) | `TrackerPlus_PERF_a89491c.ptf` | `0bafc2d11fc6e48f62460768583bdc7ea6288b57211565b3bcfd1e91bac95e92` |
| Recovery firmware (v1.20.1) | `TrackerPlus_Twisted_1.20.1.ptf` | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` |
| Card files | `3_SD_CARD/Firmware` (both firmware files), `3_SD_CARD/PerfBench` (`SMOKE.txt`, `RUN.txt`, 26 samples) | in `MANIFEST.sha256` |
| Tools | `verify_package.py`, `analyze_perf.py`, `analyze_loopback.py` | in `MANIFEST.sha256` |

CI checked the finished package with its own `verify_package.py` (36 package files and 30 card files, 0 problems).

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
