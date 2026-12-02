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
