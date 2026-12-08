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
| 1 | The runner has only been compiled; needs state-machine and mock-filesystem tests | High | `TwistedBenchCore` + 248 checks in 12 groups, in CI | TWP-044, awaiting review |
| 2 | Skipped or interrupted tests must not count as successful | High | One result per run; only all-ok is a pass | TWP-044, awaiting review |
| 3 | Smoke-only configuration that cannot proceed without owner action | High | Smoke-only card; full plan held; pass tied to the firmware build | TWP-045, awaiting review |
| 4 | JUNO and REESE need further validation | Medium | Extended comparisons; one tie difference found and declared | TWP-030, 041, 046 |
| 5 | All six workstreams to produce implementation | Medium | Commits on P1–P6 | WORKSTREAMS.md |
| 6 | Consolidate PT, TWP and IR | Medium | TWP and IR consolidated; PT column still empty | Blocked: PT register not supplied |

## Outcome (review 04, `bcc4c28` / `a89491c` / `dcd0b79`)

- JUNO and REESE conditionally accepted for further validation. No production merge.
- Continue implementation; activate all six workstreams.
- Complete the runner's safety validation with host tests; smoke-only configuration.

## Review request 5

| Item | Value |
|---|---|
| Date submitted | 2026-12-03 |
| Branches and heads | P1 `28c1b12`; P2 `9f043d2`; P3 `86ed54f`; P4 `a280afc`; P5 `2233966`; P6 `edea604`; `perf/phase0-1` (this documentation; see `git log`). `main` unchanged at `1dff845`. |
| CI | 47082449547 (P6 profiling, **owner package**), 47082462533 (P6 release flags), 47081452990 (P1), 47081636322 (P3), 47081743172 and 47081758489 (P4), 47082487435 (P2), 47082502115 (P5). All succeeded; all three products built in each. |
| Owner package | `hardware-test-package` of run 47082449547. Diagnostic `TrackerPlus_PERF_edea604.ptf`, SHA-256 `afef11af11f14e330142a12f6928e2b6c25647f1996119b920b572770d1e85ae`. Recovery `TrackerPlus_Twisted_1.20.1.ptf`, SHA-256 `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da`. |
| Claims | **No CPU recovery. No hardware measurement of any kind.** Candidates are shown equal in output, not faster. Targets (20 %, 30 % stretch, 80 % peak) are targets. |

### Requested items

| Review 04 asked for | Where |
|---|---|
| 1. New implementation commits from P1–P5 | WORKSTREAMS.md "Status at review 05"; `COMMITS.txt` and the patches in the bundle |
| 2. Benchmark runner safety test evidence | HARDWARE_TEST_PLAN.md "Runner safety tests"; TWP-044; `test_bench_runner.cpp`; CI log extract |
| 3. Deterministic DSP comparison results | DSP_VALIDATION.md §2b "Review 04 validation" |
| 4. Updated CPU and memory budget reports | CPU_BUDGET.md §6; MEMORY_BUDGET.md §1d; MEMORY_RECOVERY.md §6 |
| 5. Exact hardware test package | HARDWARE_TEST_PLAN.md "Package" |
| 6. Successful CI results | BASELINE_REPORT.md §4d; `ci_evidence/` |
| 7. Remaining owner actions | Below |

### Remaining owner actions

1. **Run the smoke test** with the package of run 47082449547 (about 3 minutes on the unit), and send back the `PerfBench` folder and `TwistedPerf.txt` from the card. Everything measured depends on this.
2. Only after a pass: copy `RUN.txt` to the card and run the full plan.
3. Supply the **PT-001–034** register, so the consolidation can be completed.
4. Create the `recovery/v1.20.1` tag on `1dff845` (the developer's environment cannot push tags).
5. Decide the SDRAM recovery target (TWP-031) and whether the CRAFTY delay may be skipped when its mix is zero (TWP-051).
6. Still open from earlier: `TwistedCrash.txt` after any freeze; the upstream merge choice; the Music Production Protection requirements document.

### Developer self-check

| Check | Result |
|---|---|
| Firmware builds, 3 products | Success in all eight CI runs |
| Benchmark runner host tests | 248 checks, 0 failed (CI, also under sanitizers); 10 of 10 deliberate faults caught (local) |
| Profiler tests (incl. new T20, T21), tool and loopback self-tests, SHA-256 | Pass (CI) |
| `verify_package.py` on the real package | 36 + 29 files, 0 problems (CI) |
| DSP comparisons | JUNO, REESE, SUB bit-exact; glide exact |
| Runner, package or any candidate on hardware | **Not done** |

### Points for the reviewer

1. **TWP-046:** the JUNO candidate is not identical arithmetic in one constructed case (one unit in the last place of the chorus phase). The review 04 submission said the conversion gave the same result as the old code; that was too strong. Please rule on it.
2. **TWP-041:** the "delayed to the next block" limit stated at review 04 is withdrawn, with the reasoning and its one assumption.
3. **TWP-047:** the SUB renders do not reach the slow path; the direct expression test covers it. Please check that this is enough.
4. The mock in `test_bench_runner.cpp` is the developer's model of the firmware. A wrong model would pass the tests and fail on the unit. `TwistedBench.cpp` (the real side) is short and worth reading against it.
5. Cancel still relies on the Play key reaching the sequencer while a message is on screen. Untested on hardware; switching off is the fallback.
6. CI does not fail when a host test fails; the developer checks exit statuses by hand. A broken test file was pushed once this round and caught that way.

### Reviewer findings (review 05)

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| IR-013 | Diagnostic firmware `TrackerPlus_PERF_edea604.ptf` did not start on the owner's Tracker+ (black screen, nothing lit; v1.20.1 restored by the reset button) | Critical | Investigation and correction: IR-013_STARTUP_FAILURE.md; TWP-052 to TWP-055 | Awaiting review; flashing suspended |

## Review request 6 (IR-013 root cause and corrective action)

| Item | Value |
|---|---|
| Date submitted | 2026-12-08 |
| Branches and heads | `fix/ir-013-startup` `15ec684`; `audit/ir-013-stable-1.20.1` `b63c733`; `audit/ir-013-failed-edea604` `8d9dfe9`; `perf/phase0-1` (this documentation). `main` unchanged at `1dff845`. Bootloader untouched. |
| CI | 48139436832 (v1.20.1 audit), 48139465290 (failed build audit), 48139706502 (A), 48139723673 (B), 48139741327 (C): all succeeded |
| Claims | **The cause is probable, not proven.** No corrected build has been started on hardware. No performance claim. |

### What is submitted

| Review asked for | Where |
|---|---|
| Start-up and initialisation sequence | IR-013_STARTUP_FAILURE.md §3 |
| External SDRAM initialisation; static placement and zero-initialisation; linker configuration | §3, §4, §5 |
| Profiler and TwistedBench initialisation; watchdog and fault handling; stack and heap | §5 |
| Differences between the stable and diagnostic binaries | §4 (audit of both images) |
| Cause not assumed without evidence | §4.3 (shown / not shown), §6 (what would confirm or refute) |
| Minimal diagnostic firmware, runner disabled | §8, build B |
| Instrumentation introduced incrementally | §8, builds A → B → C; boot-stage trace §7 |
| Failed firmware and evidence preserved | §9 |
| Owner flashing suspended | HARDWARE_TEST_PLAN.md banner |
| P1–P5 continue | WORKSTREAMS.md "Status after IR-013": unaffected, but no new candidate this round |
| Bootloader and production firmware untouched | Yes |

### Owner actions (none involves flashing)

1. **Do not flash anything** from this programme until the reviewer says so.
2. Look on the SD card for `/TwistedCrash.txt` and send it if it is there (IR-013 document §6).
3. Keep the downloaded `hardware-test-package` zip of run 47082449547 as evidence.
4. Still open: the PT-001–034 register; the `recovery/v1.20.1` tag; the SDRAM target; the CRAFTY delay decision.

### Reviewer findings (review 06)

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| 1 | Verify boot-trace register handling cannot destroy real crash evidence | High | Two weaknesses found and corrected; 33 host checks | TWP-056, TWP-058, awaiting review |
| 2 | Verify the clearing timer measures time after start-up, not uptime | High | It measured uptime; corrected and tested | TWP-058, awaiting review |
| 3 | Verify deferred external RAM initialisation completes before every consumer | High | Consumers listed; storage detached before clearing; test T22 | Awaiting review |
| 4 | Demonstrate the start-up audit on deliberately defective images | High | Six images built; a gap found (tail call) and closed | TWP-059, awaiting review |
| 5 | Confirm host-test and DSP-test failures reach the CI conclusion | High | They did not; corrected; three deliberate-failure runs | TWP-057, awaiting review |
| 6 | Dedicated Build A recovery and testing package | High | Built by CI, contents enforced | Awaiting review |
| 7 | Resume P1–P5; apply the start-up rules to every profiling branch | Medium | Rules on all six branches; compiler experiments; **no new DSP candidate** | WORKSTREAMS.md |

## Outcome (review 06, `15ec684` / `48491fd`)

- Premature external SDRAM access accepted as the leading hypothesis; not confirmed until there is hardware evidence.
- Correction conditionally accepted (NOINIT placement, deferred construction, linker assertions, start-up audit).
- Six checks before further flashing. Sequence A → B → C; Build A not skipped; explicit owner action and a successful result at each stage.
- Resume P1–P5. No previous profiling firmware to be flashed.

## Review request 7 (pre-flash checks for Build A)

| Item | Value |
|---|---|
| Date submitted | 2026-12-08 |
| Branches and heads | `fix/ir-013-startup` `7d78123` (= `perf/p2-memory`, `perf/p5-scheduling`, `perf/p6-bench-automation`); `perf/p1-synth-engines` `4e6d42e`; `perf/p3-sample-playback` `7e66664`; `perf/p4-compiler-dsp` `a315f40`; `test/ir-013-audit-selftest` `61b12c2` (never merged); `perf/phase0-1` (this documentation). `main` unchanged at `1dff845`. Bootloader untouched. |
| CI (current heads) | 48153175688 (A), 48153186609 (B), 48153199426 (C), 48153212062 (P1), 48153225240 (P3), 48153236118 (P4): all succeeded |
| CI (must fail, and did) | 48145677120, 48145689067, 48147531864 (deliberate test failures); 48151512587, 48151526614, 48151538596, 48151552560, 48151565756 (defective images) |
| Proposed for flashing, after clearance | **Build A only:** `TrackerPlus_BOOT_7d78123.ptf`, SHA-256 `b2649ff69c0c7f30b1c9eadc2e9117429a3c9c7a18cd2f69f150c4980b3f9919`, in artifact `start-check-package-build-A` of run 48153175688 |
| Claims | The root cause is a hypothesis. **No build of this programme has yet started on a Tracker.** No performance claim. |

### Where each item is

| Review 06 asked for | Where |
|---|---|
| Items 1 to 6 | REVIEW_06_PREFLIGHT.md, sections 1 to 6 |
| Hardware sequence A → B → C | REVIEW_06_PREFLIGHT.md "Hardware sequence"; HARDWARE_TEST_PLAN.md banner |
| Failed start-up evidence preserved | Package instructions section E; IR-013_STARTUP_FAILURE.md §9 |
| P1–P5 and the start-up rules on every branch | WORKSTREAMS.md "Status at review 06"; TWP-060 |

### Points for the reviewer

1. **TWP-056** changes the crash recorder in Build A (one-line reorder), beyond what review 06 asked. It was found by the new test and makes the evidence from a failed start better. Please accept or reject it explicitly.
2. A record held in the SNVS registers is released only when the report file could be opened. If the card is missing, the same record is reported again at the next start.
3. The audit tolerates two constructors because they are unchanged from v1.20.1, by name. A change to either would need the list revisiting.
4. **TWP-060:** is a per-file `-fno-math-errno` within the programme's floating-point restriction? It changes no in-range result, but it is one of the options `-ffast-math` contains.
5. The developer still cannot say how the owner's unit behaves with two `.ptf` files in `/Firmware` during reset-button recovery. The instructions say to recover as on 8 December and to report the steps.
6. P1–P5 progress this round is thin, and the document says so.

### Owner actions

1. **Do not flash until the reviewer clears Build A.**
2. Now, without flashing: copy `/TwistedCrash.txt` from the SD card if it exists, and send it.
3. After clearance: download `start-check-package-build-A` from run 48153175688 and follow its `INSTRUCTIONS.html` (about 10 minutes). Send back what section D or E asks for.
4. Say how you recovered on 8 December (which files were in `/Firmware`, was the power kept on).
5. Decide: is `-fno-math-errno` acceptable for experiments (TWP-060)?
6. Still open: PT-001–034 register; `recovery/v1.20.1` tag; SDRAM target; CRAFTY delay decision.

### Reviewer findings (review 07 and its addendum)

| # | Finding | Developer response | Status |
|---|---|---|---|
| 1 | Build A conditionally approved; B and C on hold | Firmware unchanged; package instructions corrected | REVIEW_07_STATUS.md §1 |
| 2 | Verify write completion before clearing retained crash evidence | Done for B and C (`ebafd6e`); Build A as approved | TWP-063 |
| 3 | Document limits of constructor analysis and crash-record persistence | REVIEW_07_STATUS.md §3 | Done |
| 4 | Recovery instructions: only the recovery firmware in `/Firmware` | Done in the package, with a verifier check | Done |
| 5 | Bounded `-fno-math-errno` experiments with analysis and validation | REVIEW_07_STATUS.md §4 | Host evidence complete; target comparison open |
| 6 | Owner's crash log; meaning of reset reason 00000002 | REVIEW_07_STATUS.md §0 | Recorded against IR-013; inconclusive |
| 7 | Accelerate P1–P5 | CRAFTY candidates and comparison; `lroundf` validation. P3 and P5 implementation not reached this round. | REVIEW_07_STATUS.md §5 |

## Review request 8

One page: **REVIEW_07_STATUS.md**. Heads: `fix/ir-013-startup` `ebafd6e` (= P2, P5, P6); P1 `fbc0960`; P3 `7e66664`; P4 `9c8a24e`; `pkg/build-a-approved` (packaging only). `main` unchanged at `1dff845`.

Points for the reviewer:

1. Which Build A package should the owner follow? The firmware is the same in all three; the developer recommends the latest because of the recovery rule and the expected restart message.
2. TWP-061 (CRAFTY) adds 64 B of external RAM outside sample memory. Acceptable?
3. P3 (granular, wavetable, playback loops) and P5 (SD service, GUI) have no new code this round. The next step is a host render harness for the sample player, so that those changes can be checked sample for sample like the synth engines.

### Reviewer decisions (review 08)

Build A package of run 48171851153 approved; TWP-061 accepted for validation with +64 B external RAM; verified write accepted for later diagnostic builds; `-fno-math-errno` experiments continue; B and C on hold. Next deliverable: the `AudioPlayMemory` harness.

## Review request 9

One page: **REVIEW_08_STATUS.md**. Heads: P3 `88cceb8` (new); P1 `fbc0960`; P4 `9c8a24e`; `fix/ir-013-startup` `ebafd6e` (= P2, P5, P6). `main` unchanged at `1dff845`. Build A not rebuilt.

Points for the reviewer:

1. The harness uses the audio library's own C versions of its ARM helper instructions. Is that an acceptable basis for sample-player equivalence?
2. TWP-062 is bit-exact but its benefit is unknown until it is timed.
3. No granular candidate was found worth making. The placement of the granular and wavetable routines in flash may matter more than their arithmetic.
4. TWP-064 (idle voices sending zeros) is the first audio-graph finding; it needs a measurement and then a decision, since it is not bit-exact.

### Reviewer findings (review 09)

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| — | — | — | — | — |
