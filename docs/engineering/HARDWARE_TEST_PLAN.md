# Hardware Test Plan – session 1 (owner)

**Superseded by the hardware test package (review 02).** The owner's steps are the numbered, printable `INSTRUCTIONS.html` inside the package. This page records what the package is and what each step proves.

## Package

The `hardware-test-package` artifact is built by CI for every profiling build of `perf/p6-bench-automation`. Current: run **46899419834**, commit `f7ada60`.

| Folder | Content | SHA-256 |
|---|---|---|
| `1_DIAGNOSTIC_FIRMWARE` | `TrackerPlus_PERF_f7ada60.ptf` | `99644de311def773df2636b95e6d8c2f2817fdae2d5c313e444820111ca2c8af` |
| `2_RECOVERY_FIRMWARE` | `TrackerPlus_Twisted_1.20.1.ptf` (downloaded from release v1.20.1 by CI and checked against the recorded hash) | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` |
| `3_SD_CARD/PerfBench` | `RUN.txt` (plan) and `Samples/` (26 WAV files plus manifest) | `RUN.txt`: `4ac1344d…7a04`; samples match `REFERENCE_MANIFEST.sha256` |
| `4_TOOLS` | `analyze_perf.py`, `analyze_loopback.py` | in `MANIFEST.sha256` |
| `INSTRUCTIONS.html` | 16 numbered steps, printable | in `MANIFEST.sha256` |
| `MANIFEST.sha256` | hash of every file in the package | — |

## What the owner does (summary)

The work comes down to two firmware flashes and no manual project building. Total time is about 90 minutes, mostly unattended:
1. Save the open project and back up the card.
2. Copy `PerfBench` to the card.
3. Flash the diagnostic firmware.
4. Wait while it builds the projects (about 10 min) and runs the plan (about 70 min).
5. Optional: listen during B05–B07, and record the output during L01.
6. Copy `TwistedPerf.txt` and `RunLog.txt` off the card. Optionally run the two analysis tools.
7. Flash the recovery firmware and reopen the own project.

## What each part proves

| Evidence | Covers |
|---|---|
| `TwistedPerf.txt` records with valid CRC, one per planned run (`analyze_perf.py`) | B01–B08 and E01–E12 baseline figures; per-engine CPU; profiler cost on target (`profiler_cost_cycles`, IR-005); heap and stack low points (memory recovery) |
| Deadline counters in every record | Real-time integrity: overruns, ceiling breaches, late callbacks, underruns (IR-012) |
| L01 recording and `analyze_loopback.py` | Audible continuity of the real output: gaps, repeats, clicks (IR-012) |
| Listening notes | Owner judgement (IR-012) |
| `RunLog.txt` | That the runner worked as designed (TWP-035) |

## Instrumentation overhead on hardware (IR-005)

The `profiler_cost_cycles` line gives the on-target cost of:
- the meter path that release builds run
- the window and histogram bookkeeping
- a handoff, a reset and an engine record

All are measured with the real code on the unit, so no extra firmware flash is needed for this.

A three-build comparison (baseline v1.20.1 / release instrumentation / profiling) needs two more flashes and the old, less accurate meter. It is **optional**, and only needed if the reviewer asks for it after seeing the calibration figures.
