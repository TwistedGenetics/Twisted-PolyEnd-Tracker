# Independent Review

**Reviewer:** ChatGPT (engineering authority). **Developer:** Claude. **Final approval:** product owner.

## Review request 1 – Phase 0 and Phase 1

| Item | Value |
|---|---|
| Date submitted | 2026-12-02 |
| Branch | `perf/phase0-1` |
| Commits | `34308b9` Phase 0 build reports; `e7d97f5` Phase 1 profiler and counters; `d5ba421` reports printed to the CI log; `27e1349` profiling reports while stopped; then the documentation commit (see `git log`) |
| Baseline | `1dff845` (tooling-only branch `perf/baseline-1dff845`) |
| Claims | None about performance. Only that the instrumentation is correct and the audio output is unchanged. |

### What to review

1. `core/source/Profiler.h/.cpp`:
   - seqlock correctness (single core; the audio interrupt is the only writer)
   - wrap-safe arithmetic
   - period calculation
   - percentile method: 0.5 % bins; the upper edge of the bin is reported, so results lean up to 0.5 % high
   - report contents against BENCHMARK_SPECIFICATION §1
2. `core/include/TwistedPerf.h` and the four counter sites: is each counter written from one context only? `AudioStream::allocate` could be called from more than one interrupt level. A lost increment on a simultaneous failure is accepted as a limitation; please confirm.
3. `platforms/imx/source/interruptsControl.cpp`: IRQ-off timing assumes the NVIC disable and enable do not nest, which matches the hardware.
4. `core/source/Tracker.cpp`: main-loop timing (profiling builds only) and the `audioCallbackSkipped()` call in render mode.
5. `.github/workflows/build.yml` and `tools/perf/build_reports.sh`: reports only; `perf_build` builds are never released.
6. ISSUE_REGISTER severities, BENCHMARK_SPECIFICATION definitions, and the working meanings of gates G0–G6.

### Developer self-check (not a substitute for review)

| Check | Result |
|---|---|
| Host test `tools/perf/test_profiler.cpp`, release and `TWISTED_PERF` | Pass (also run in CI: `profiler_host_test.txt`) |
| Host syntax check of every changed core file, both builds | No errors or warnings in changed code |
| Firmware builds (CI, GNU Arm 10.3-2021.10), release and profiling | All three products build and link: runs 46883879854 and 46883885286 (BASELINE_REPORT.md §4) |
| Mandatory restrictions | None touched (PERFORMANCE_MASTER_PLAN §2) |
| Hardware run | **Not done.** Needs the owner's Tracker+ |

### Outcome (review 01, commit `f9e6611`)

- **G0:** conditional pass. **G1:** corrections required.
- Parallel investigation may continue. Production integration is not authorised.
- Mandatory corrections IR-001 to IR-008 and additional requirements 1 to 10 were raised. Responses are under review request 2.

---

## Review request 2 – corrections to review 01

| Item | Value |
|---|---|
| Date submitted | 2026-12-02 |
| Branch | `perf/phase0-1` (no production merge) |
| Code commit | `74098ae` (review 01 corrections) |
| CI | 46888389562 (release flags), 46888395621 (profiling): all three products built and linked; host tests passed |
| Owner test artifact | `TrackerPlus_PERF_74098ae.ptf`, SHA-256 `a9d12665df4d7e84e434ebe8fdfbf2d2ce8dc322a31019f33379956bb81d2e8a` (run 46888395621) |
| Claims | No CPU recovery is claimed. Instrumentation correctness on host tests only. On-target cost and audio smoke test are pending the hardware session. |

### Mandatory corrections

| Review 01 | Register | What changed | Evidence |
|---|---|---|---|
| IR-001 Histogram consistency | TWP-019 | Two windows; O(1) swap by the audio interrupt at a block start on request; the main loop owns the closed window until it has formatted it and handed it back cleared. Stats, histogram, engines and audio-context counters all come from one window. No interrupt masking, except a bounded fallback swap if the interrupt has not run for 1 s. | Host T11, T15; histogram total printed beside the block count; mutation check |
| IR-002 Sequence protection | TWP-004 | Reset, period change, interval figures and tempMax reset all moved inside the single bracket in `stopMeasuringAudio` | Host T8a, T8b, T8c; two mutation checks |
| IR-003 Lost reports | TWP-020 | Every boundary closes a window into a slot. Drops, merged boundaries and forced handoffs are counted in every report. Static slots, so no allocation. | Host T13 |
| IR-004 SD persistence | TWP-021 | Open, bytes-written and post-close file size are checked. 3 retries 2 s apart, then counted as lost. No-card waits without using attempts. Writes only when stopped, idle and with no streaming read in flight. | Host T14 |
| IR-005 Calibration | TWP-022 | Real start/stop on a separate instance with compiler barriers. Costs for meter, window, handoff, reset and engine record. CI disassembly shows the real calls. | `TrackerPlus_perf_placement.txt`; host T16; **on-target pending** (HARDWARE_TEST_PLAN step 3) |
| IR-006 Counter concurrency | TWP-023 | Writer contexts documented; atomic increments (LDREX/STREX) from a flash helper; monotonic counters with window edge values; IRQ-off timing in thread mode only | Host T10 (4 threads, exact count) |
| IR-007 Histogram overflow | TWP-024 | `>200.0 (overflow bin)`; `blocks_over_200_pct`; static histogram | Host T12 |
| IR-008 Changing block lengths | TWP-003 | Q16 share of each block's own deadline; interval judged by the previous block's period; length range and changes reported | Host T9 |

### Additional requirements

| # | Response |
|---|---|
| 1 | Consolidated register with TWP ↔ IR traceability (ISSUE_REGISTER.md). **PT-001–034 still not received**; the PT column is ready for it. |
| 2 | Memory budgets kept and updated (MEMORY_BUDGET.md §1a). ITC 3.33 KiB → 3.30 KiB with release instrumentation; DTC margin 7.69 KiB unchanged. |
| 3 | DTC stack margin treated as mandatory: the release instrumentation now adds **0 B** to DTC (counters moved to SRAM_OC, profiling data to external RAM). |
| 4 | Reproducible benchmark projects: deterministic sample generator with a reference manifest, and step-by-step recipes (BENCHMARK_PROJECTS.md). The projects themselves have to be built on the unit by the owner, then hashed. |
| 5 | Per-engine render timing for every registered engine in profiling builds (TWP-025); engine suite E01–E13 in BENCHMARK_SPECIFICATION §5 and DSP_VALIDATION §3. |
| 6 | Earlier CRAFTY gains recorded as unverified (TWP-015). |
| 7 | Recovery hashes recorded (BASELINE_REPORT §2); the owner is asked to create the tag. |
| 8 | Audio smoke test for instrumentation builds defined (DSP_VALIDATION §2, HARDWARE_TEST_PLAN step 2); results pending. |
| 9 | Restrictions retained: no clock, bootloader, audio-quality or sample-memory change. `SAMPLE_MEMORY_SIZE` is unchanged; the profiling build's external RAM comes from the linker's unused 39 KB. |
| 10 | Read-only notes in OPTIMISATION_DECISIONS.md; nothing integrated. |

### Developer self-check

| Check | Result |
|---|---|
| Host tests, release and profiling, -O2 and ASan+UBSan | Pass, locally and in CI |
| Mutation checks (local) | No writer odd marker: 13 failures. No reader re-check: T8b fails. No handoff: T11 fails. |
| Syntax check of changed files, IMX and MK66 configurations | Clean |
| CI firmware builds, 3 products × 2 configurations | Success |
| Hardware | **Not done.** HARDWARE_TEST_PLAN.md session 1 |

### Reviewer findings (review 02)

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| — | — | — | — | — |

### Decision

| Gate | Reviewer | Owner | Date |
|---|---|---|---|
| G0 | Conditional pass (review 01) | — | 2026-12-02 |
| G1 | Corrections required (review 01); resubmitted | — | — |


---

## Outcome (review 02, `01cf856` / `74098ae`)

- Phase 1 is conditionally accepted for continued investigation. G0 and G1 are conditional.
- New findings: IR-009 to IR-012.
- Parallel workstreams P1–P6 are authorised.
- Requested: a hardware test package that needs less owner work, the PT register, memory recovery proposals and a per-engine budget.
- No production merge.

## Review request 3

| Item | Value |
|---|---|
| Date submitted | 2026-12-02 |
| Branches | `perf/phase0-1` (instrumentation + documentation); `perf/p6-bench-automation` (runner + package); `perf/p1-synth-engines` … `perf/p5-scheduling` (created, investigation only) |
| Commits | `5ebb1eb` (IR-009–012), `4e24c62` (MK66 fix), `d3dce51` + `f7ada60` (P6), then the documentation commit |
| CI | 46897859992 (phase0-1, release flags), 46897865309 (P6, release flags), 46899419834 (P6, profiling, **owner package**): all three products built and linked; all host and tool tests passed |
| Owner artifact | `hardware-test-package` from run 46899419834. Diagnostic firmware `TrackerPlus_PERF_f7ada60.ptf`, SHA-256 `99644de3…c8af`. Recovery `TrackerPlus_Twisted_1.20.1.ptf`, SHA-256 `3c44815d…32da` (hash-checked by CI). |
| Claims | No CPU recovery. No hardware measurement yet. |

### Responses to IR-009 – IR-012

| Finding | Register | Response | Evidence |
|---|---|---|---|
| IR-009 Partial SD writes | TWP-026 | Record IDs; byte-count and CRC-32 footer; retry rewrites at the record's own offset; footer read back; the analysis tool rejects incomplete records | Host T17 and a mutation check; CI runs `analyze_perf.py` on real formatter output (3 valid, 1 rejected) |
| IR-010 Window boundaries | TWP-027 | `audio_window_ms`, `main_window_ms` and `boundary_skew_us` (open/close) reported per record; the main-loop window starts at the take | Host T18 |
| IR-011 Forced handoff | TWP-028 | Audio IRQ state saved and restored (IMX and MK66); contexts checked: sleep, offline render, thread mode only | Host T19 |
| IR-012 Real-time integrity | TWP-029 | Deadline counters per run; L01 loopback capture with `analyze_loopback.py`; listening check; export comparison optional | Analyser self-test in CI; real sine file passes; injected gap found at 10.000 s |

### Other requests

| Request | Response |
|---|---|
| Parallel workstreams P1–P6 | Branches created; scope, dependencies and status in WORKSTREAMS.md |
| Initial hotspot investigation | HOTSPOTS.md, from a CI static scan of the disassembly plus code reading. Top candidate: JUNO chorus phase in software double per sample (H-01 / TWP-030). Not measured, no claim. |
| Reduce owner workload | The diagnostic firmware builds the benchmark projects itself, using the firmware's own save code, and runs the plan unattended. One package: diagnostic and recovery firmware, SD files and samples, tools, printable numbered instructions, SHA-256 manifest. Two flashes in total; no manual project building. |
| Generate valid project files automatically | Generated on the unit by the firmware's own code (BENCHMARK_PROJECTS.md explains why not off-device). The frozen project folder can go into later packages. |
| Consolidated register | TWP-001–036 with IR-001–012 traceability. **PT-001–034 still not received.** |
| Memory recovery | MEMORY_RECOVERY.md. The ITC/DTC targets depend on one FlexRAM bank move (firmware start-up, not bootloader) funded by measured heap headroom. The SDRAM 8–16 MiB target is not reachable without sample memory (5.40 MiB non-sample in total). |
| Per-engine CPU budget | CPU_BUDGET.md §5: all 12 selectable engines, proposed budgets, measured columns pending |
| Profiler overhead on hardware | `profiler_cost_cycles` from the package run (real code on target); the three-build comparison is optional |

### Developer self-check

| Check | Result |
|---|---|
| Host tests (release and profiling, -O2 and ASan+UBSan) | Pass, locally and in CI |
| Mutation checks (local) | Retry-appends instead of rewriting at the offset: T17 fails (2 failures). Earlier mutants still caught. |
| Analysis tools | `analyze_perf.py` on formatter output: 3 valid / 1 rejected, as designed. `analyze_loopback.py` self-test and real-file tests pass. |
| Sample determinism | Two generations byte-identical; CI regeneration matches the reference manifest |
| Hardware | **Not done.** The benchmark runner itself is untested on a unit (TWP-035). |

### Reviewer findings (review 03)

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| — | — | — | — | — |


---

## Outcome (review 03, `f7ada60` / `0129fc1`, CI 46899419834)

- Continue accelerated parallel development; the automated hardware package is to be prepared for controlled owner testing, subject to nine checks.
- Priorities: JUNO double precision; CRAFTY, REESE and SUB; granular envelope and pitch; wavetable interpolation; scratch-buffer lifetimes; selective compiler optimisation; GUI and storage scheduling.
- No FlexRAM, heap, stack or sample-capacity change without review and owner approval.
- Consolidate PT, TWP and IR; keep history.

## Review request 4

| Item | Value |
|---|---|
| Date submitted | 2026-12-03 |
| Branches and heads | `perf/p6-bench-automation` `a89491c`; `perf/p1-synth-engines` `bcc4c28`; `perf/phase0-1` (this documentation; see `git log`); `perf/p2`–`p5` unchanged at `0129fc1` |
| CI | 47012657899 (P6 profiling, **owner package**), 47011555609 (P6 release flags), 47012598574 (P1 release flags): all three products built and linked in each; all host, tool and DSP checks passed |
| Owner package | `hardware-test-package` of run 47012657899. Diagnostic `TrackerPlus_PERF_a89491c.ptf`, SHA-256 `0bafc2d11fc6e48f62460768583bdc7ea6288b57211565b3bcfd1e91bac95e92`. Recovery `TrackerPlus_Twisted_1.20.1.ptf`, SHA-256 `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da`. |
| Claims | No CPU recovery. No hardware measurement. The candidates are shown equal in output, not faster. |

### Requested items

| Review 03 asked for | Where |
|---|---|
| Hardware test readiness | HARDWARE_TEST_PLAN.md (nine checks, each with its response and evidence; what is still unproven) |
| Short smoke-test package | Same package: `SMOKE.txt` runs first (about 3 minutes); the full plan needs `SMOKE_PASSED.txt` |
| Parallel optimisation branch progress | WORKSTREAMS.md "Status at review 04" |
| Initial DSP equivalence tests | DSP_VALIDATION.md §2b; `tools/perf/dsp/` on `perf/p1-synth-engines` |
| Updated memory budgets | MEMORY_BUDGET.md §1c; MEMORY_RECOVERY.md §5–7 |
| Exact commit hashes and CI evidence | This table; BASELINE_REPORT.md §4c |
| Consolidated register | ISSUE_REGISTER.md: TWP-001–043, IR-001–012 and the review 03 package checks. **PT-001–034 has still not been supplied to the developer.** |

### Developer self-check

| Check | Result |
|---|---|
| Firmware builds, 3 products | Success in all three CI runs |
| Profiler host tests, analysis-tool tests, loopback self-test | Pass (CI) |
| On-unit SHA-256 code against `sha256sum` | 3 of 3 match (CI) |
| `verify_package.py` on the real package | 36 + 30 files, 0 problems (CI); a damaged copy is reported (local) |
| DSP comparisons | JUNO and REESE bit-exact; mutation check detects a wrong phase |
| Benchmark runner on hardware | **Not done** (TWP-035). The runner's new logic (marker, smoke gate, cancel, state file, restore) has no host test: it was checked by compiling and code reading only. |

### Points for the reviewer

1. `TwistedBench.cpp` is the riskiest file in this submission, because it drives file operations and has only been compiled. Please read its start checks (`kWaitBoot`), the cancel rule and the ending path (`kFlush` → `kRestoreWait` → `kFinal`).
2. Cancel relies on the Play key changing the sequencer state while a message is on screen. If that does not work on the unit, switching off is the fallback.
3. The REESE candidate delays a mid-block change of the distortion settings to the next block.

### Reviewer findings (review 04)

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| — | — | — | — | — |
