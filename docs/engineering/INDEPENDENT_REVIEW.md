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

### Reviewer findings

| # | Finding | Severity | Developer response | Status |
|---|---|---|---|---|
| — | — | — | — | — |

### Decision

| Gate | Reviewer | Owner | Date |
|---|---|---|---|
| G0 | — | — | — |
| G1 | — | — | — |
