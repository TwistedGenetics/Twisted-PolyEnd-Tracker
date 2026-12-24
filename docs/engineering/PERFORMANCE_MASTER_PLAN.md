# Performance Recovery Programme – Master Plan

> **Closed for the accepted scope, 24 December 2026 (ChatGPT).** The benchmarks B01 to B16 were never run, so no benchmark improvement is claimed and the targets below stay unverified.

| Item | Value |
|---|---|
| Instruction | Engineering implementation instruction 001 |
| Audit baseline | `1dff845b088104306589aa0fe8a0f73821bdc249` (main, firmware v1.20.1) |
| Working branch | `perf/phase0-1` (nothing merged to `main`) |
| Baseline tooling branch | `perf/baseline-1dff845` (baseline + reports only, no firmware code change) |
| Roles | ChatGPT: engineering authority and independent reviewer. Claude: primary developer. Product owner (Jamie): final approval |
| Status | **2026-12-08: Build A passed on hardware.** Build B (profiler) and Build C (benchmark runner) are delivered for the baseline measurement; a consolidated optimised candidate is on `perf/optimised-candidate`, to be compared with the baseline once it exists (REVIEW_09_STATUS.md). No performance improvement is claimed: there is no measurement yet. No production merge, bootloader change, overclocking, global fast-math or sample-capacity change. |

## 1. Objectives

| Target | Definition | Status |
|---|---|---|
| Primary | 20 % relative reduction in audio-callback CPU (mean and p99) on the agreed benchmarks | Not measured yet |
| Stretch | 30 % relative reduction | Not measured yet |
| Ceiling | Audio-callback peak below 80 % of the block period on every benchmark | Not measured yet |

These are targets. None is an achieved measurement. Earlier release notes that described CRAFTY as "about 40 % lighter" (v1.19.4 and v1.19.5) were estimates made without a validated profiler. Under this programme they count as unverified (see TWP-015).

## 2. Mandatory restrictions (carried into every phase)

- Do not modify the bootloader.
- Do not overclock the hardware.
- Do not remove existing features.
- Do not reduce audio sample rates, interpolation quality or bit depth to achieve performance improvements.
- Do not globally enable unsafe floating-point optimisations.
- Do not change established project formats without owner approval.
- Do not reduce resident sample memory allocations without workload testing and approval.
- Do not merge unvalidated optimisations directly into main.
- Preserve a known-good recovery firmware.
- Respect the Twisted Genetics Music Production Protection requirements when using local build infrastructure. That document has not been supplied yet. All builds so far ran on GitHub-hosted CI, not on local infrastructure.

How Phase 0/1 complies with them:
- No bootloader, clock, sample-rate, interpolation, bit-depth, float-flag or file-format change.
- `SAMPLE_MEMORY_SIZE` is unchanged.
- All work is on branches.

## 3. Phases

| Phase | Content | State |
|---|---|---|
| 0 – Baseline | Freeze the baseline, keep a recovery image, add CI reports (map, sections, symbols, stack, hashes), toolchain record | Delivered (`34308b9`) |
| 1 – Instrumentation | Profiler fixes and extensions, failure counters, developer profiling build, benchmark definitions | Delivered (`e7d97f5`). Review 01 corrections delivered (`74098ae`), awaiting review 02 and hardware runs |
| 2 – Measurement | Run B01–B16 on hardware with the profiling build, at the baseline and at each candidate | Not started (needs a hardware operator) |
| 3 – Candidate optimisations | One change per branch, each with an issue, a hypothesis, DSP validation and before/after numbers | Not started |
| 4 – Independent review | ChatGPT review of each candidate against this plan | Not started |
| 5 – Integration | Owner-approved merge to `main`, recovery image kept | Not started |

## 4. Approval gates

The instruction names gates G0 to G6. The text of each gate was not in the material available to the developer, so the meanings below are a working assumption. The reviewer should replace them with the instruction's wording.

| Gate | Working meaning | State |
|---|---|---|
| G0 | Baseline frozen, recovery image identified | Conditional pass (reviews 01, 02). Open condition: recovery tag (owner action) |
| G1 | Instrumentation reviewed and accepted | Conditional (review 02), pending IR-009–012 and physical validation (hardware session 1) |
| G2 | Baseline measurements complete on hardware | Open |
| G3 | Candidate change reviewed (design and DSP equivalence) | Open |
| G4 | Candidate measured against baseline, no regressions | Open |
| G5 | Independent review sign-off | Open |
| G6 | Owner approval and release | Open |

## 5. How measurements are made

- **Release builds** keep the bug-fixed profiler (title bar meter, Config screen) and the always-on failure counters. Each counter costs one increment, and only on a failure path.
- **Developer profiling builds** (`TWISTED_PERF`) are made by running the workflow manually with `perf_build = true`. The files are named `*_PERF_<sha>.ptf` and are never released. Each time playback stops, they append one block to `/TwistedPerf.txt` on the SD card, covering the run that just ended.
- Results are always recorded against a commit hash (BASELINE_REPORT.md, then one table per candidate).

## 6. Missing inputs (requested from the product owner)

1. The independent issue register PT-001 to PT-034. It is still not received, although reviews 01 and 02 ask for it to be consolidated; the engineering audit cannot close without it. ISSUE_REGISTER.md maps TWP to IR and has an empty PT column ready.
2. The Twisted Genetics Music Production Protection requirements.
3. The instruction's own definitions of B01–B16 and G0–G6, if they differ from the working versions here.
4. Hardware revision identifiers for the test unit(s).
5. A protected `recovery/v1.20.1` tag, created by the owner (the development environment cannot push tags).
6. The hardware session in HARDWARE_TEST_PLAN.md, and the benchmark projects built from BENCHMARK_PROJECTS.md.

## 7. Process notes

- The repository's pull-request check rejects AI `Co-authored-by` trailers, and this programme's commits carry one. Reviews therefore use branches plus manually started CI runs, not pull requests, unless the owner decides otherwise.
- Pushing tags from the development environment was refused (HTTP 403). Section 2 of BASELINE_REPORT.md says how the recovery image is identified instead.
