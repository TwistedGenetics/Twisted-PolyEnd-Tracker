# Issue Register (consolidated)

This register covers three sources:
- the developer's own findings, **TWP-xxx** (canonical IDs)
- the findings of independent review 01, **IR-001 to IR-008**
- the findings and package checks of reviews 02 and 03 (IR-009 to IR-012, and the review 03 hardware-package checks)
- the independent register **PT-001 to PT-034**, which **has still not been received** by the developer (asked for in reviews 01, 02 and 03). Its column below stays empty until it is. No historical finding has been removed or renumbered. Each PT item will then be mapped to an existing TWP item, or added as a new one, so that nothing is duplicated.

## Traceability

| TWP | Title | Review 01 | PT | Status |
|---|---|---|---|---|
| TWP-001 | Divide by zero before the first block | — | ? | Fixed – awaiting review |
| TWP-002 | Sum overflow | — | ? | Fixed – awaiting review |
| TWP-003 | Fixed rate and block length | IR-008 | ? | Fixed (per-block deadline) – awaiting review |
| TWP-004 | Unprotected reads and resets | IR-002 | ? | Fixed (all writes in the bracket) – awaiting review |
| TWP-005 | Virtual calls in the measurement path | — | ? | Fixed – awaiting review |
| TWP-006 | Meter leaves out part of the audio interrupt | — | ? | Open |
| TWP-007 | Silent allocation failures | IR-006 | ? | Instrumented (atomic) |
| TWP-008 | Silent streaming underruns | IR-006 | ? | Instrumented (atomic) |
| TWP-009 | Synchronous SD reads | IR-006 | ? | Instrumented (atomic) |
| TWP-010 | Audio interrupt held off | IR-006 | ? | Instrumented (thread mode only) |
| TWP-011 | Global interrupt-off sections | — | ? | Open |
| TWP-012 | Meter code in QSPI | — | ? | Open (candidate) |
| TWP-013 | Freeze and reboot | — | ? | Open |
| TWP-014 | Heap fragmentation not visible | — | ? | Open |
| TWP-015 | Earlier claims unverified | Additional req. 6 | ? | Open |
| TWP-016 | Recovery provenance | Additional req. 7 | ? | Fix prepared, in review (25 Dec) |
| TWP-017 | Fast-RAM headroom | Additional req. 2 | ? | Constraint |
| TWP-018 | Stack frames against 20 KB stack | Additional req. 3 | ? | Instrumented |
| TWP-019 | Histogram read while being written | IR-001 | ? | Fixed – awaiting review |
| TWP-020 | Benchmark run lost when a report is pending | IR-003 | ? | Fixed – awaiting review |
| TWP-021 | Report freed without being stored | IR-004 | ? | Fixed – awaiting review |
| TWP-022 | Calibration could be optimised away | IR-005 | ? | Fixed (on-target figures pending) |
| TWP-023 | Counter increments could be lost | IR-006 | ? | Fixed – awaiting review |
| TWP-024 | Overflow bin shown as a percentile | IR-007 | ? | Fixed – awaiting review |
| TWP-025 | No per-engine figures | Additional req. 5 | ? | Instrumented |
| TWP-026 | Partial or duplicate SD records | IR-009 | ? | Fixed – awaiting review |
| TWP-027 | Audio and main-loop windows end at different moments | IR-010 | ? | Fixed (reported separately, with skew) – awaiting review |
| TWP-028 | Forced handoff re-enabled the audio interrupt unconditionally | IR-011 | ? | Fixed – awaiting review |
| TWP-029 | Offline export does not prove real-time integrity | IR-012 | ? | Tools and procedure delivered; hardware pending |
| TWP-030 | JUNO chorus phase in software double per sample | Review 02 (P1), review 03 priority 1 | ? | Candidate on `perf/p1-synth-engines`; renders bit-exact on host, one rounding-tie difference recorded in TWP-046; speed unmeasured |
| TWP-031 | SDRAM recovery target cannot be met without sample memory | Review 02 (memory) | ? | Owner decision |
| TWP-032 | Benchmark runner buffers landed in DTC | (found in CI) | ? | Fixed, **but the fix caused TWP-052**; corrected again on `fix/ir-013-startup` |
| TWP-033 | Stock engines are a prebuilt proprietary library | Review 02 (P1) | ? | Constraint |
| TWP-034 | Wavetable engine type not selectable | Review 02 (engine suite) | ? | Recorded; E-suite is E01–E12 |
| TWP-035 | Benchmark runner not yet run on hardware | Review 02 (P6) | ? | Open risk |
| TWP-036 | MK66 build break: no `NVIC_GetEnableIRQ` | (found in CI) | ? | Fixed |
| TWP-037 | Benchmark runner could write into a folder it did not make | Review 03 (package: paths, overwrite) | ? | Fixed – awaiting review |
| TWP-038 | Recovery firmware not verified before testing | Review 03 (package: integrity, SHA-256) | ? | Fixed – awaiting review |
| TWP-039 | No short first run, no cancel, no flush or power-down step | Review 03 (package: smoke, cancel, flush, power) | ? | Fixed – awaiting review |
| TWP-040 | Unexpected restart could loop or lose its evidence | Review 03 (package: crash evidence) | ? | Fixed – awaiting review |
| TWP-041 | REESE distortion constants recomputed per sample | Review 03 (P1 priority 2) | ? | Candidate, bit-exact on host; speed unmeasured |
| TWP-042 | Shared scratch buffer has overlapping users | Review 03 (priority 5), review 04 (P2) | ? | No overlap found by code reading; runtime watch added; hardware pending |
| TWP-043 | Runner's later buffers landed in DTC again | (found in CI) | ? | Fixed |
| TWP-044 | Runner logic had no tests; skipped or interrupted runs could read as done | Review 04 (runner tests, accounting) | ? | Fixed – awaiting review |
| TWP-045 | Smoke test led into the full plan after a power cycle | Review 04 (smoke-only configuration) | ? | Fixed – awaiting review |
| TWP-046 | JUNO candidate: phase differs by one unit in the last place at rounding ties | Review 04 (JUNO validation) | ? | Measured on host; owner and reviewer to accept or reject |
| TWP-047 | SUB fold drive calls `fmod` for every sample | Review 04 (P1: SUB) | ? | Candidate, bit-exact on host; speed unmeasured |
| TWP-048 | Glide time worked out in double precision | Review 04 (P3) | ? | Candidate, exact for all inputs; speed unmeasured |
| TWP-049 | `-O3` on four engine files: size cost known, speed unknown | Review 04 (P4) | ? | Experiment recorded; no change adopted |
| TWP-050 | SD stream service gap was not measured | Review 04 (P5) | ? | Instrumented |
| TWP-051 | CRAFTY delay line runs when its mix is zero | Review 04, review 08 | ? | Investigated: nothing can be skipped without losing delay state. Closed, no change |
| TWP-052 | **Diagnostic firmware does not start on the Tracker+** (external RAM written before `main`) | **IR-013** (hardware defect report, 2026-12-08) | ? | Probable cause found; correction built; **not verified on hardware; flashing suspended** |
| TWP-053 | Nothing checked what runs before `main` | IR-013 | ? | Fixed – awaiting review (linker check and CI gate) |
| TWP-054 | A fault before the display starts gives an endless, silent restart loop | IR-013 | ? | Open (recorded limitation) |
| TWP-055 | No build from the programme branches had ever been started on a Tracker, and the submissions did not say so | IR-013 | ? | Process corrected; start-up check is now the first hardware step |
| TWP-056 | Crash recorder's full RAM record never passed its own check (also in v1.20.1) | Review 06 (item 1, found while testing) | ? | Fixed on `fix/ir-013-startup` – awaiting review |
| TWP-057 | DSP check script tested `grep`'s exit status, not the comparison's; host-test failures did not fail CI | Review 06 (item 5) | ? | Fixed – awaiting review |
| TWP-058 | Boot trace could overwrite a waiting crash record; its "finished" timer measured uptime | Review 06 (items 1, 2) | ? | Fixed – awaiting review |
| TWP-059 | Start-up audit missed a write made through a tail call | Review 06 (item 4, found by the defective-image test) | ? | Fixed – awaiting review |
| TWP-060 | `-fno-math-errno` on four engine files: 400 fewer maths-library call sites; equivalence on the target unproven | Review 06 (compiler experiments) | ? | Experiment recorded; nothing adopted |
| TWP-061 | CRAFTY: ladder/303 gains formed for every sample; LO-FI divides per sample | Review 07 (CRAFTY optimisation) | ? | Candidates on `perf/p1-synth-engines`; bit-exact on host; speed unmeasured |
| TWP-062 | Wavetable playback loop keeps its counters in object members | Review 07, review 08 | ? | Candidate on `perf/p3-sample-playback` (`88cceb8`); bit-exact on host; speed unmeasured |
| TWP-063 | A held crash record was released when the report file opened, not when the write was verified | Review 07 | ? | Fixed for Builds B and C (`ebafd6e`); Build A as approved |
| TWP-064 | Idle sample voices send a block of zeros through filter, amplifier and mixers every block | Review 08 (audio graph investigation) | ? | Found by reading; unmeasured; no change made |
| TWP-065 | Granular envelope index: one integer division per sample | Review 09 (item 4) | ? | Investigated: exact form exists (all inputs checked); not applied, no evidence of gain |
| TWP-066 | Wavetable and granular routines run from flash; control-rate routines occupy ITC | Review 09 (items 5, 6) | ? | Experiment `exp/itc-wavetable` builds; cold ITC list recorded; nothing adopted until measured |
| TWP-067 | Build B: heap damage after selecting synth instruments (two faults) | Build B hardware run | ? | **Closed for candidate `fc60c05`** (ChatGPT, 24 Dec): no new fault in Builds D to H and Phase 2. v1.20.1 still has it |
| TWP-068 | Audio interrupt held off for 244.9 ms | Build B hardware run | ? | Measured; caller not yet identified; fix not started |
| TWP-069 | Stock firmware runs the processor at 720 MHz | Build B clock check | ? | Found by reading; measurement and owner decision pending |
| TWP-070 | CRAFTY Mutate percentage shows only a `2` | `f92b542` hardware test | ? | Fixed in `9254890`; **passed on hardware** 23 Dec |
| TWP-071 | SUB2 factory presets not found on the unit | `f92b542` hardware test | ? | Labels fixed in `9254890`; preset access **passed on hardware** 23 Dec |
| TWP-072 | CRAFTY popups keep a pointer to local text | Review of TWP-070 | ? | Fixed in `9254890`; **accepted on host tests** (24 Dec), not reported on hardware |
| TWP-073 | CRAFTY Mutate: the Save As label is centred on the button's edge | `9254890` hardware test | ? | Fixed in `fc60c05`; **accepted on host tests** (24 Dec); Save As works on hardware, label position not reported |
| TWP-074 | CRAFTY Save As does not keep wavetable files | `9254890` hardware test | ? | Fixed in `fc60c05` (bank version 2); passed on hardware, except the missing file: **accepted on host tests** (24 Dec), not tried on hardware |
| TWP-075 | CRAFTY Library refuses a part whose modulation slot aims at its own source | Host test of TWP-074 | ? | Fixed in `fc60c05`; reviewed (PASS), built; **passed on hardware** 23 Dec |
| TWP-076 | Some synth patches sound quiet compared with samples | `fc60c05` hardware test | ? | Measured; no fault found; no gain change authorised (24 Dec) |
| TWP-077 | Long main-loop delays recorded | `fc60c05` hardware test | ? | Located: screen actions and card work, up to 1,042 ms in playback; no dropout, but longer than the 371 ms stream buffer; streaming acceptance passed 24 Dec, risk kept open |
| TWP-078 | CRAFTY wavetable files look missing during a re-scan | Reading for TG-111 | ? | Confirmed (24 Dec); also in v1.20.1; correction planned with TG-111, not authorised |
| TWP-079 | A damaged wavetable index can swap wavetables in projects | Reading for TG-111 | ? | Open: simulated on the host; also in v1.20.1; correction planned with TG-111, not authorised |

Source locations refer to the audit baseline `1dff845` unless a later commit is named.

**Review status values:**
- *Open*: not worked on
- *Fixed – awaiting review*: code change on `perf/phase0-1`, not reviewed
- *Instrumented*: now measurable, not changed
- *Accepted* / *Rejected*: set by the reviewer

**Measured results:** "None yet" means no hardware run has been made with the profiling build. Host-test results are stated where they exist.

---

### TWP-001 Profiler average divides by zero before the first block
- **Source:** `core/source/Profiler.cpp:136` (`usage.average = sumOfSamples / samples;`)
- **Evidence:** `samples` is 0 after `resetMeasuringAudio()` and at start-up, until the next audio block. Any reader in that window (title bar, Config screen) does an integer divide by zero. On Cortex-M7 that gives 0, or a UsageFault if DIV_0_TRP is set.
- **Severity:** Medium (correctness of a diagnostic; possible fault)
- **Proposed correction:** Return zeros when no block has been measured.
- **Test requirements:** Host test case 1 (`tools/perf/test_profiler.cpp`). On hardware: open Config → Firmware straight after boot and after a reset.
- **Measured results:** Host test passes on `e7d97f5`.
- **Review status:** Fixed – awaiting review

### TWP-002 Profiler sum overflows (signed 32-bit)
- **Source:** `core/source/Profiler.h:50` (`int sumOfSamples`), `Profiler.cpp:130`
- **Evidence:** The sum is in µs, one sample per 2.9 ms block. At 50 % load (~1450 µs per block), INT_MAX is reached after about 1.48 M blocks, which is about 72 minutes. Signed overflow is undefined behaviour; in practice the average goes negative or wrong. The sum is only cleared by a reset, so long sessions report a false average.
- **Severity:** Medium
- **Proposed correction:** 64-bit unsigned sum in cycles.
- **Test requirements:** Host test case 7 (3 M blocks at 99 %, sum over 2³², correct mean).
- **Measured results:** Host test passes on `e7d97f5`.
- **Review status:** Fixed – awaiting review

### TWP-003 Profiler deadline uses a fixed 44100 Hz and a fixed block length (IR-008)
- **Source:** `core/source/Profiler.h:43-44`
- **Evidence:** The Original Tracker (MK66) runs at 44117.647 Hz, and the block length the callback receives is ignored.
- **Severity:** Low (error ≈ 0.04 % on MK66, but the method is wrong)
- **Proposed correction:** The period is computed from the platform sample rate and the actual `length` passed to `updateAudioBuffers`.
- **Review 01 (IR-008):** each block is now also stored as a share of its *own* deadline (Q16), and the mean, percentiles, minimum and maximum use that share.
  - Overruns and ceiling breaches compare cycles with that block's own period.
  - A start-to-start interval is judged against the previous block's period, which is the block it spans.
  - The report gives the block-length range and how many times the length changed.
- **Test requirements:** Host tests:
  - the period is 1 741 497 cycles at 600 MHz, 128 samples, 44100 Hz
  - T9: alternating 128- and 64-sample blocks at 50 % give a 50 % mean, no false overruns or late calls, and 199 length changes; a 64-sample block at 75 % of a 128 period counts as an overrun
- **Measured results:** Host test passes.
- **Review status:** Fixed – awaiting review

### TWP-004 Profiler data read and reset from the main loop without protection
- **Source:** `Profiler.cpp:99-104` (reset), `:136-145` (read and `tempMax` reset)
- **Evidence:** The audio interrupt writes the fields while the main loop reads them field by field and also writes `tempMaxSampleUs = 0` and the reset values. A block that lands mid-read gives a torn snapshot (for example an average from one block and a count from another). A reset can be half-applied.
- **Severity:** Medium (wrong figures; misleading during tuning)
- **Proposed correction:** The audio interrupt is the only writer. The main loop reads through a sequence counter (seqlock) and asks for resets with flags, which the interrupt applies.
- **Review 01 (IR-002):**
  - The first version left the interval figures (start of block), the period change and the reset outside the bracket.
  - All of them now sit inside one bracket in `stopMeasuringAudio`: a reset is taken at start and applied in the bracket at stop; the interval is kept privately until then.
- **Test requirements:** Host tests T8a, T8b and T8c:
  - a reader running inside the writer's bracket refuses
  - three blocks injected between the copy and the re-check force retries, and the accepted copy is self-consistent
  - a block-length change shows up together with its period
- **Mutation checks:**
  - Removing the writer's odd marker fails 13 checks.
  - Removing the reader's re-check fails T8b.
- Hardware: hold the Config screen open during B03 and check the figures are steady.
- **Measured results:** Host tests pass in CI (`74098ae`), including under AddressSanitizer and UndefinedBehaviorSanitizer.
- **Review status:** Fixed – awaiting review

### TWP-005 Profiler measurement path costs three virtual call chains per block
- **Source:** `Profiler.cpp:111, 123-124`
- **Evidence:** Each start and stop goes through `Tracker::getInstance()->getPlatform()->getTimer()`, which is several indirect calls from flash code inside the audio interrupt.
- **Severity:** Low
- **Proposed correction:** Cache the `Timer*` at `init()`. The developer build reports the remaining bookkeeping cost as "start+stop bookkeeping … cycles".
- **Test requirements:** Profiling build report line `profiler:`.
- **Measured results:** None yet.
- **Review status:** Fixed – awaiting review

### TWP-006 Audio meter leaves out part of the audio interrupt
- **Source:** `platforms/imx/source/PlatformTrackerIMX.cpp:93-95` (`usbAudio->beginFillData()` / `finishFillData()` sit outside the measured region). The input callback `updateInputAudioBuffers` (line 106) is not measured. Interrupt entry and exit are not measured either.
- **Evidence:** Code inspection.
- **Severity:** Medium (the meter under-reports total audio-interrupt load, so the 80 % ceiling could be breached while the meter shows less)
- **Proposed correction:** Phase 2: add a second measurement around the whole DMA handler in developer builds and report both. Not done yet, to keep Phase 1 small.
- **Test requirements:** B01 to B03 with and without USB audio connected.
- **Measured results:** None yet.
- **Review status:** Open

### TWP-007 Audio block allocation failures are silent
- **Source:** `core/libs/Audio/AudioStream.cpp:100-103` (`return NULL`)
- **Evidence:** When the pool is exhausted, `allocate()` returns NULL and the caller drops audio with no record.
- **Severity:** Medium (cause of dropouts that cannot be seen)
- **Proposed correction:** Always-on counter `twPerfCounters.audioAllocFail`. The report also states the pool high-water mark (`AudioStream::memory_used_max`).
- **Test requirements:** Every benchmark reports the allocation failure count.
- **Measured results:** None yet.
- **Review status:** Instrumented

### TWP-008 Streaming underruns are silent
- **Source:** `core/AudioEngine/VoiceStreamManager.cpp:1084-1091` (`if (!hit) … return 0;`)
- **Evidence:** When the streamed sample data is not loaded in time, the voice outputs zeros and restarts its fade-in. This is audible as a gap or click, and there is no record of it.
- **Severity:** High for streaming-heavy projects
- **Proposed correction:** Always-on counter `streamMissSamples` (counted per missed sample frame, on channel 0).
- **Test requirements:** B07 and B08 (streaming) report it. Validate on hardware that a deliberately overloaded SD card raises the count, and that a normal run keeps it at zero, so the counter is not triggered by normal voice start-up.
- **Measured results:** None yet.
- **Review status:** Instrumented (interpretation needs hardware validation)

### TWP-009 Synchronous SD reads in the main loop
- **Source:** `VoiceStreamManager.cpp:1699` (synchronous fill) and `:1752` (fallback when an async read cannot start)
- **Evidence:** A synchronous fill blocks the main loop for the length of an SD read. The UI, MIDI-out timing and further stream scheduling all wait.
- **Severity:** Medium
- **Proposed correction:** Counters `streamSyncFill` and `streamSyncFallback`, plus the main-loop `sd_stream` slot timing in profiling builds.
- **Test requirements:** B07 and B08.
- **Measured results:** None yet.
- **Review status:** Instrumented

### TWP-010 Audio interrupt held off by UI and synth code for an unmeasured time
- **Source:** 22 `DISABLE_AUDIO_INTERRUPTS()` sections in the core:
  - 12 in `core/interface/instrumentEditor/SynthPatchEditor.cpp`
  - 4 in `core/synth/Synth.cpp`, including `assignPatch` at :195 and :283 and `setVoiceCount` at :245
  - 3 in `mtAudioEngine.cpp`
  - 1 each in `SdStream.cpp`, `SynthEditor.cpp` and `fileManagerSamples.cpp`
- **Evidence:** If any section runs longer than about one block period (2.9 ms) while the DMA buffer drains, the next audio block is late, which produces a click or dropout. `assignPatch` on heavy engines (CRAFTY, DX7) is the main suspect. It matches the user reports of clicks and stalls when changing patches.
- **Severity:** High (likely contributor to dropouts; unproven)
- **Proposed correction:** In profiling builds (IMX), the time from disable to enable is measured, along with the return address of the longest section. The report gives the count and the maximum. Any fix waits for data.
- **Test requirements:** B10 (patch changes during playback), B11 (Random Patch during playback).
- **Measured results:** None yet.
- **Review status:** Instrumented (IMX only; MK66 not instrumented)

### TWP-011 Global interrupt-disabled sections not measured
- **Source:** 14 `DISABLE_GLOBAL_INTERRUPTS()` uses in `core` (for example `AudioStream::allocate`)
- **Evidence:** Code inspection; most are short.
- **Severity:** Low
- **Proposed correction:** None in Phase 1. Revisit if B-runs show late callbacks that the audio-IRQ timing does not explain.
- **Test requirements:** `late_callbacks` against `audio_irq_off` in reports.
- **Measured results:** None yet.
- **Review status:** Open

### TWP-012 Audio meter code runs from QSPI flash inside the interrupt
- **Source:** `Profiler.cpp` has no `AUDIO_CORE_RAM` placement.
- **Evidence:** Code inspection. An I-cache miss on XIP flash costs much more than ITC.
- **Severity:** Low
- **Proposed correction:** Candidate only: move start and stop to ITC (about 300 bytes; ITC has about 3.4 KB free). Not done, because it is an optimisation and ITC is scarce (MEMORY_BUDGET.md).
- **Test requirements:** Profiler overhead line before and after.
- **Measured results:** None yet.
- **Review status:** Open (candidate)

### TWP-013 Freeze and reboot of unknown cause
- **Source:** Unknown. The crash recorder (`platforms/imx/source/TwistedCrash.cpp`, v1.19.0 and v1.19.6) is in place.
- **Evidence:** User reports of occasional freezes followed by reboots. `TwistedCrash.txt` was not produced before v1.19.6 (the noinit record was probably cleared by the bootloader; the SNVS backup was added for this). No report has been received since.
- **Severity:** High
- **Proposed correction:** Collect `TwistedCrash.txt` from v1.19.6 or later. Profiling-build runs also show whether heap low points or overruns come before a freeze.
- **Test requirements:** B16 (soak).
- **Measured results:** None yet.
- **Review status:** Open

### TWP-014 Heap watch shows total free bytes, not fragmentation
- **Source:** `Profiler::freeRamBytes()` uses `mallinfo().fordblks`
- **Evidence:** newlib-nano's `mallinfo` gives free bytes, not the largest free block, so an allocation can fail with plenty of bytes free. Allocation failure currently ends in a recorded restart (`twCrashOutOfMemory`).
- **Severity:** Low (measurement limit)
- **Proposed correction:** None in Phase 1. If heap minimum figures come close to the largest request sizes, add a largest-free-block walk to the profiling build.
- **Test requirements:** B16.
- **Measured results:** None yet.
- **Review status:** Open

### TWP-015 Earlier performance claims are not measured results
- **Source:** Release notes v1.19.3 to v1.19.5 (CRAFTY "about 40 % lighter")
- **Evidence:** The figure came from reasoning about removed work and from title-bar observations, not from a validated profiler or a fixed benchmark.
- **Severity:** Process
- **Proposed correction:** Treat as unverified. Re-measure CRAFTY with B05 against v1.19.3 if the owner wants the figure confirmed.
- **Test requirements:** B05.
- **Measured results:** None.
- **Review status:** Open

### TWP-016 Recovery image provenance
- **Source:** Release v1.20.1. The tag `v1.20.1` points at `839d605`, but its assets were rebuilt and overwritten by the push of `1dff845` on 2026-12-02 11:49 UTC (`overwrite_files: true` in the release step).
- **Evidence:** Asset `updated_at` times. `git diff 839d605 1dff845` touches only `docs/`, so the firmware sources are identical.
- **Severity:** Medium (process). Any later push to `main` without a version bump would overwrite the recovery files again.
- **Proposed correction:** The owner creates a protected tag and release for the recovery image (tag push from the development environment was refused). Rule: never push to `main` without a version bump during the programme.
- **Test requirements:** SHA-256 of the recovery `.ptf` matches BASELINE_REPORT.md before any hardware test.
- **Measured results:** Hashes recorded.
- **Review status:** Open – owner action

### TWP-017 Fast-RAM headroom limits optimisation options
- **Source:** Linker regions (see MEMORY_BUDGET.md)
- **Evidence:** EXTERNAL_RAM is nearly full: Twisted carve-outs are taken from `SAMPLE_MEMORY_SIZE`. DTC has about 7.7 KB free, ITC about 3.4 KB and SRAM_OC about 5.4 KB (pre-baseline figures; CI reports give exact numbers).
- **Severity:** Medium (constraint)
- **Proposed correction:** Every candidate states its memory cost per region. Sample memory is not reduced without approval.
- **Test requirements:** CI `*_sections.txt` and `linker_regions.txt` for every candidate.
- **Measured results:** See BASELINE_REPORT.md.
- **Review status:** Open

### TWP-018 Large stack frames against a 20 KB main stack with 7.9 KB slack
- **Source:** CI `TrackerPlus_stack_usage.txt` (baseline `23f2099`):
  - `cDisplay::readImgFromSd` 5 072 B
  - `display.cpp:400` 5 024 B
  - `ProjectSave::copyInstruments` 4 832 B
  - `fileManagerExport.cpp:342` 4 216 B
  - `cFileManager::saveSampleDataToWorkspace` 4 168 B
  - Layout: `platforms/imx/linker/linkerScript.ld:331-352`
- **Evidence:** The stack is 20 480 B at the top of DTC. Below its base there is only 7 876 B of slack before the heap (MEMORY_BUDGET.md §1). A main-loop call chain through two or three of these frames, plus any interrupt frames on top, could pass the stack base. Nothing would trap it; the heap would be silently corrupted. That fits a freeze or reboot that turns up later and at random (TWP-013). Not proven.
- **Severity:** High (possible cause of TWP-013; unproven)
- **Proposed correction:** Measure first. The profiling build reports `stack_high_water_bytes`, which shows the deepest use within the 20 KB. If B15 or B16 shows more than about 16 KB, move the largest frames' buffers off the stack, for example into a shared buffer in external RAM. That change would get its own review.
- **Test requirements:** B15 (load, save, export, screenshots), B16.
- **Measured results:** None yet.
- **Review status:** Instrumented

### TWP-019 Histogram read while the audio interrupt writes it (IR-001)
- **Source:** First Phase 1 version, `Profiler.cpp:450-477` at `f9e6611`
- **Evidence:** Review 01. The percentiles came from the live histogram, in two passes, while blocks kept arriving, and from a different moment than the audio snapshot.
- **Severity:** Medium (benchmark figures not from one window)
- **Correction (`74098ae`):**
  - Two windows, each holding stats, histogram, engine times and audio-context counters at its edges.
  - The audio interrupt writes only the active window.
  - On request, the interrupt swaps the windows at the start of a block in O(1). It masks no interrupts and clears nothing, because the main loop clears a window before handing it back.
  - The closed window belongs to the main loop until it has been formatted and cleared.
  - If the interrupt does not run for 1 s (sleep), the main loop swaps with only the audio interrupt held off, for a few instructions, and counts it (`forced_handoffs`).
  - The report prints the histogram total next to the block count, as a coherence check.
- **Test requirements:**
  - Host T11: 500 blocks, then a handoff, then 51 more. The closed window holds exactly the 500 blocks, its histogram total is 500, and its counters and engine times are its own.
  - Host T15: forced handoff.
  - Mutation check: removing the handoff fails T11.
- **Measured results:** Host tests pass.
- **Review status:** Fixed – awaiting review

### TWP-020 A benchmark run could be reset without a report (IR-003)
- **Source:** `Profiler.cpp:516-519` at `f9e6611`
- **Evidence:** Review 01. `requestReport()`'s result was ignored at play-stop.
- **Severity:** Medium
- **Correction (`74098ae`):**
  - Each boundary (play-start, play-stop, every 120 s while stopped) closes a window. Each closed window either becomes a report in one of two slots or is counted as `dropped`.
  - A boundary that arrives while one is pending is counted as `merged_boundaries`.
  - Every report prints all of these counters, so a gap can always be seen.
  - Slots are static (external RAM), so no allocation can fail.
- **Test requirements:** Host T13 (slots full → dropped; merged boundary).
- **Measured results:** Host tests pass.
- **Review status:** Fixed – awaiting review

### TWP-021 Report freed without checking that it was stored (IR-004)
- **Source:** `Profiler.cpp:645-675` at `f9e6611`
- **Evidence:** Review 01.
- **Severity:** Medium
- **Correction (`74098ae`):**
  - The SD writer checks that the file opened and that every byte was written.
  - `closeFile()` reports nothing, so the writer also checks that the file size afterwards equals the size before plus the report.
  - A failure is retried up to 3 times, 2 s apart, then counted as `lost`.
  - With no card, no attempt is used up; the report simply waits.
  - Writes only happen when the transport is stopped, the file manager is idle and no streaming read is in flight (`isAsyncReadBusy()`), and at most one report per main-loop pass.
  - A file over 512 KB is renamed to `/TwistedPerf.old.txt` instead of being deleted.
- **Test requirements:** Host T14 (no write while playing; not-ready costs no attempt; three failures → lost; success frees the slot).
- **Measured results:** Host tests pass. On-card behaviour still needs hardware.
- **Review status:** Fixed – awaiting review

### TWP-022 Calibration could be removed by the optimiser (IR-005)
- **Source:** `Profiler.cpp:391-426` at `f9e6611`
- **Evidence:** Review 01. It used scratch variables, not the real code.
- **Severity:** Medium
- **Correction (`74098ae`):**
  - Calibration now calls the real `startMeasuringAudio`/`stopMeasuringAudio` on a separate Profiler instance with the same timer. Compiler barriers (`asm volatile` with a memory clobber) keep each run from being merged or removed.
  - It reports min and mean cycles for:
    - an empty timed region
    - the meter only (the release-build path)
    - meter + window + histogram
    - a block that takes a window handoff
    - a block that applies a reset
    - one engine-time record
- **Assembly check (CI `TrackerPlus_perf_placement.txt`, `74098ae` profiling build):** `Profiler::calibrate()` contains 4 `bl Profiler::startMeasuringAudio()`, 4 `bl Profiler::stopMeasuringAudio(int)`, 1 `bl Profiler::engineRendered` and 12 `blx r3` timer reads. The real code is called.
- **Test requirements:** Host T16 counts timer reads (at least 5 120). On hardware: the cost line from a real unit, plus the three-build comparison (HARDWARE_TEST_PLAN.md).
- **Measured results:** Host only. **On-target cost not measured yet.**
- **Review status:** Fixed – on-target figures pending

### TWP-023 Counter increments could be lost (IR-006)
- **Source:** `core/include/TwistedPerf.h` at `f9e6611`
- **Evidence:** Review 01. `AudioStream::allocate()` is called by:
  - the audio output interrupt
  - the audio input callback
  - the USB audio interrupt (MK66, `usb_audio.cpp`)
  - the main loop in render mode
- **Severity:** Low (diagnostic accuracy)
- **Correction (`74098ae`):**
  - Writer contexts are documented in the header.
  - Every increment goes through `twPerfCount()`, an atomic `__atomic_fetch_add`. That is LDREX/STREX on Cortex-M4/M7, with no interrupt masking.
  - The function lives in flash, so fast-RAM callers only gain a call.
  - Counters never reset; windows store the value at each edge and take differences, which wrap correctly.
  - IRQ-off timing state is written only from thread mode; handler-mode calls are counted, not timed.
- **Test requirements:** Host T10: 4 threads × 250 000 increments = exactly 1 000 000.
- **Measured results:** Host test passes.
- **Review status:** Fixed – awaiting review

### TWP-024 Overflow bin reported as a precise percentile (IR-007)
- **Source:** `Profiler::audioPercentileTenths` at `f9e6611`
- **Evidence:** Review 01.
- **Severity:** Low
- **Correction (`74098ae`):**
  - A percentile that falls in the ≥200 % bin is printed as `>200.0 (overflow bin)`.
  - `blocks_over_200_pct` gives the count.
  - The maximum is still reported exactly, from cycles.
  - The histogram is static storage, so there is no allocation failure case. Calibration buffers are allocated, and a failure there is reported as "not calibrated".
- **Test requirements:** Host T12.
- **Measured results:** Host tests pass.
- **Review status:** Fixed – awaiting review

### TWP-025 No per-engine CPU figures (additional requirement 5)
- **Source:** `core/libs/Audio/synth_PolySynth.cpp` (`PolySynth::update`)
- **Evidence:** Review 01 asks for CRAFTY, REESE, SUB and every other registered engine in the profiling suite.
- **Severity:** Medium (needed to target optimisation)
- **Correction (`74098ae`, profiling builds only):** Each synth part's render is timed and stored in the active window under its engine type. That covers all 14 `InstrumentTypeId` slots, including REESE, CRAFTY, SUB, JUNO and DX7. The report lists renders, mean µs, max µs and mean share of the period for each engine.
- **Cost:** ITC +376 B in the profiling build only, because `PolySynth::update` lives in ITC. Release builds are unchanged.
- **Test requirements:** Host T11 (engine figures stay in their window). On hardware: the engine suite E01–E13 (BENCHMARK_SPECIFICATION.md §5).
- **Measured results:** None yet.
- **Review status:** Instrumented

### TWP-026 Partial or duplicate report records after a failed SD write (IR-009)
- **Source:** `Profiler::serviceReport` / `SdReportSink` at `74098ae`
- **Evidence:** Review 02. A failed append followed by a retry could leave the half-written copy in front of the full one.
- **Severity:** Medium (corrupt or duplicated benchmark data)
- **Correction (`5ebb1eb`):**
  - **Record format:** each record carries an ID (`<boot id>-<window>`) and ends with a footer giving the byte count and the CRC-32 of the record.
  - **Retries:** the first attempt notes the file offset; each retry rewrites the same record at that offset (opened without truncation, `kWriteOpen`). The partial copy is replaced with identical bytes, not followed by a second copy.
  - **Verification:** after closing, the record's last 64 bytes (the footer) are read back and compared.
  - **Lost records:** a record still failing after 3 attempts stays incomplete. It is counted as lost, and the analysis tool rejects it, because it has no valid footer.
  - **File rotation:** a full file is rotated to `.old` only at the start of a new record.
- **Test requirements:**
  - Host T17: a half-written first attempt followed by a retry gives exactly 2 valid records and 0 broken ones; three failures give 1 rejected record; CRC-32 of `"123456789"` is `CBF43926`.
  - Mutation check: a retry that appends instead of rewriting fails T17.
  - CI runs `analyze_perf.py` on the formatter's own output: 3 valid, 1 rejected.
- **Measured results:** host and CI tests pass. On-card behaviour needs hardware.
- **Review status:** Fixed – awaiting review

### TWP-027 Audio and main-loop measurement windows end at different moments (IR-010)
- **Source:** `Profiler::swapWindows` (audio interrupt) and `Profiler::takeClosedWindow` (main loop)
- **Evidence:** Review 02.
- **Severity:** Low (figure interpretation)
- **Correction (`5ebb1eb`):**
  - Each closed window records the cycle counter when the interrupt closed it, and the main loop records when it took it.
  - Each report gives three figures:
    - `audio_window_ms`: the sum of block intervals, swap to swap
    - `main_window_ms`: take to take
    - `boundary_skew_us`, open and close: how far the main-loop window lags the audio window at each end
  - The main-loop window now starts at the take, not at the request.
- **Test requirements:** Host T18 (fields present). On hardware the skew is expected to be one main-loop pass or less; the report shows it.
- **Measured results:** Host only.
- **Review status:** Fixed – awaiting review

### TWP-028 Forced handoff enabled the audio interrupt unconditionally (IR-011)
- **Source:** `Profiler::update`, forced handoff path, at `74098ae`
- **Evidence:** Review 02. If something else had disabled the audio interrupt, the forced handoff would have re-enabled it.
- **Severity:** Medium
- **Correction (`5ebb1eb`, MK66 fix `4e24c62`):**
  - `isAudioInterruptEnabled()` was added on IMX (`NVIC_GetEnableIRQ`) and on MK66 (NVIC ISER register).
  - The forced path masks the audio interrupt, and unmasks it again, only if it was enabled. A disabled interrupt is left disabled.
- **Contexts checked:**
  - The path is only reached from `TrackerImpl::update()` at top level, which is thread mode and never inside a `DISABLE_AUDIO_INTERRUPTS` section.
  - Sleep: `TrackerImpl::update()` returns before the profiler in `shutdownStateSleep`.
  - Offline rendering: the audio interrupt keeps running and `audioCallbackSkipped()` takes the handoff, so the forced path is not needed.
- **Test requirements:** Host T19 (interrupt off: no enable or disable calls and it stays off; interrupt on: exactly one disable and one enable).
- **Measured results:** Host tests pass.
- **Review status:** Fixed – awaiting review

### TWP-029 Offline export does not establish real-time integrity (IR-012)
- **Source:** HARDWARE_TEST_PLAN (review 02 version)
- **Evidence:** Review 02. Export runs in render mode with no deadline.
- **Severity:** Process
- **Correction:**
  - **Real-time evidence** now comes from three sources:
    1. the profiler's deadline counters, kept per run (overruns, ceiling breaches, late callbacks, underruns)
    2. a **loopback / capture test**: PL01 streams a 1 kHz sine. The owner records the main output, and `tools/perf/analyze_loopback.py` finds gaps, repeats and clicks with a sine-predictor residual, allowing for clock drift between the Tracker and the recorder.
    3. an owner listening check during B05, B06 and B07
  - The export comparison stays as an optional extra.
- **Test requirements:**
  - Analyser self-test: a clean tone gives 0 events; a 2.9 ms gap and a 128-sample repeat are each found.
  - Run on the real `S_SINE_1K.wav`: PASS. The same file with one block zeroed at 10 s gives one event at 10.000 s.
- **Measured results:** tool tests pass; hardware capture pending.
- **Review status:** Procedure and tools delivered; hardware pending

### TWP-030 JUNO chorus phase in software double precision, per sample
- **Source:** `core/synth/engines/JunoSynthVoice.cpp:358–414`
- **Evidence:** CI scan: 16 software-double call sites in `JunoSynthVoice::renderVoiceAudio`. The chorus phase `cph` is a `double` advanced and compared every sample (HOTSPOTS H-01).
- **Severity:** Medium (likely the largest avoidable per-sample cost found so far; unmeasured)
- **Proposed correction (`bcc4c28`, `perf/p1-synth-engines`):**
  - The phase is kept as a 0.64 fixed-point value. It starts each 32-sample tick from the same double value as before and advances by the same step, with a 64-bit integer add that wraps by itself.
  - `phaseToFloat()` turns it into a float: the top 32 significant bits plus a sticky bit, converted by the FPU, then one exact power-of-two scale. It is the correctly rounded value of the 64-bit phase. **Correction at review 05:** that is not always the float the old code produced, because the old code rounds its phase once more, at the wrap. See TWP-046.
- **DSP comparison (CI run 47012598574, host):**
  - `phaseToFloat` against an 80-bit reference: 41.3 M values, including ties at every magnitude: 0 mismatches.
  - JUNO renders, baseline `0129fc1` against candidate: 614 cases (17 presets × chorus off/I/II/I+II × 3 notes × 3 velocities, plus two 30 s renders), 68.0 M samples: **bit-exact**.
  - Mutation check (local): a `phaseToFloat` that truncates instead of rounding differs in 15.1 M samples, so the comparison does detect a wrong phase.
- **Static evidence (CI scan):** before, the function's software-double calls included `__aeabi_dcmpge`, `__aeabi_dsub` and one each of add and `d2f` in the sample loop. After, those are gone; what remains is per-tick set-up (`fmod`, multiplies, two `d2ulz`).
- **Extended validation (review 04, CI run 47081452990, candidate `28c1b12`):** 637 cases, 240.9 M samples, bit-exact. Added: the lowest and highest notes (0 and 127), three 10-minute renders, chorus mode and preset changed while playing at several rates. The old and new chorus tick were also compared directly (TWP-046).
- **Limits:** the host is x86 with strict IEEE float; the ARM build may fuse multiply-adds, in baseline and candidate alike. Speed is not measured.
- **Test requirements:** E11 (JUNO) before and after on hardware; listening.
- **Measured results:** equivalence only. **No performance claim.**
- **Review status:** Candidate – awaiting hardware comparison and review

### TWP-031 The SDRAM recovery target cannot be met without sample memory
- **Source:** CI scan `TrackerPlus_memory_hotspots.txt`
- **Evidence:** Non-sample SDRAM totals 5.40 MiB, against a target of 8–16 MiB (MEMORY_RECOVERY §4).
- **Severity:** Planning
- **Proposed correction:** Owner decision. Either accept a realistic 0.5–1.5 MiB exploratory figure from buffer overlays, or approve a workload-tested sample-memory change.
- **Review status:** Owner decision

### TWP-032 Benchmark runner buffers landed in DTC
- **Source:** `core/source/TwistedBench.cpp` at `2eac23b`
- **Evidence:** CI. The profiling build's DTC use rose by 2 160 B.
- **Severity:** Medium (DTC is the stack margin)
- **Correction (`f7ada60`):** plan table, text and log buffers moved to external RAM `.bss`. The profiling build's DTC use is now +56 B over the baseline, from state variables.
- **Review status:** Fixed

### TWP-033 Stock engines are a prebuilt proprietary library
- **Source:** `synth/lib/libPolyDSP.a`, `libPolySynth.a` (`LICENSE-PROPRIETARY.txt`)
- **Evidence:** Simple analog, fat analog, VA, FM (stock), drum and shaping are linked from these libraries.
- **Severity:** Constraint
- **Proposed correction:** Measure only (E01–E06). Placement in ITC or flash is the only lever.
- **Review status:** Constraint

### TWP-034 Wavetable engine type is not user-selectable
- **Source:** `core/synth/Synth.h:37` (`kSynthTypes` has no `kWaveTableSynth`)
- **Evidence:** Code.
- **Severity:** Information
- **Proposed correction:** The engine suite is E01–E12, the 12 selectable engines. The earlier E-list's wavetable entry is removed.
- **Review status:** Recorded

### TWP-035 Benchmark runner has not been run on hardware
- **Source:** `core/source/TwistedBench.cpp` (P6)
- **Evidence:** Built and linked for all products in CI. It drives the file manager (new project, import, save, open) and the sequencer the way the UI does, but no unit has run it yet.
- **Severity:** Medium (risk to the test session, not to releases: profiling builds only, started only by `/PerfBench/RUN.txt`)
- **Mitigations:**
  - It refuses to start if the open project has unsaved changes.
  - Every operation has a timeout and is logged to `RunLog.txt`.
  - A failed project is skipped.
  - After a restart it resumes, reusing the projects already built.
  - The recovery firmware is in the package.
- **Test requirements:** Hardware session 1. Check `RunLog.txt` and that every planned run has a valid record.
- **Review 05 note:** the runner's decisions are now host-tested (TWP-044). What remains untested is the firmware side of the interface and the Play-key cancel on a real unit.
- **IR-013 (2026-12-08):** the first hardware attempt failed before the runner could start (TWP-052). The runner is still untested on hardware.
- **Review status:** Open risk

### TWP-036 MK66 build break: `NVIC_GetEnableIRQ` missing
- **Source:** `platforms/mk66/source/interruptsControl.cpp`
- **Evidence:** CI run 46897338682 failed (Original Tracker); the MK66 CMSIS header has no `NVIC_GetEnableIRQ`.
- **Severity:** Build
- **Correction (`4e24c62`):** reads the NVIC Interrupt Set-Enable register directly. All three products build in CI.
- **Review status:** Fixed

### TWP-037 Benchmark runner could write into a folder it did not make (review 03)
- **Source:** `core/source/TwistedBench.cpp` at `f7ada60`
- **Evidence:** Review 03 asked for the project paths and overwrite protection to be checked. The runner saved into `Projects/PerfBench` whether or not that folder already existed, and `ProjectSave` removes the destination project folder before writing it.
- **Severity:** High (owner data), in a developer build only
- **Correction (`ddd4ba9`):**
  - The runner writes only to `/PerfBench`, `Projects/PerfBench`, the Workspace (through the firmware's own new/open/import calls) and the report files.
  - `Projects/PerfBench` must be absent or carry the runner's marker file `TWISTED_BENCH_FOLDER.txt`; otherwise the runner refuses to start and touches nothing.
  - It never calls a delete function on anything outside those folders, and never saves under any other path.
  - It refuses to start while the open project has unsaved changes (the same test the Project screen uses), records which project was open, and reopens it at the end.
- **Known side effect:** the test projects appear in the recent-projects list, because `createNewProjectInWorkspace` adds to it. The instructions say so.
- **Test requirements:** code review; hardware smoke test (`RunLog.txt`).
- **Measured results:** builds in CI; not run on hardware.
- **Review status:** Fixed – awaiting review

### TWP-038 Recovery firmware not verified before testing (review 03)
- **Evidence:** Review 03: verify recovery firmware integrity; require SHA-256 verification before flashing.
- **Correction (`ddd4ba9`):**
  - CI downloads the v1.20.1 recovery file and fails the package if its SHA-256 is not the recorded one. It also fails if the hash compiled into the diagnostic firmware differs.
  - The package holds both firmware files in the card folder. `verify_package.py --card <path>` checks every file of the package and of the card copy against `MANIFEST.sha256`; the instructions make an "ALL OK - safe to flash" result a required step before flashing.
  - On the unit, the diagnostic firmware computes the SHA-256 of `/Firmware/TrackerPlus_Twisted_1.20.1.ptf` itself (`TwistedSha256.h`) and runs nothing unless it matches.
- **Test requirements:** the SHA-256 code against `sha256sum` (three files, in CI); `verify_package.py` on a good and a damaged copy (local) and on the real package (CI).
- **Measured results:** all pass.
- **Review status:** Fixed – awaiting review

### TWP-039 No short first run, no cancel, no flush or power-down step (review 03)
- **Correction (`ddd4ba9`):**
  - **Smoke test:** `/PerfBench/SMOKE.txt` runs B02, B05 and L01 for 20 s each (about 3 minutes with the builds). The full plan refuses to run until `SMOKE_PASSED.txt` exists. A smoke test passes only if every project built, every run completed, and no report was dropped, lost or left unwritten.
  - **Cancel:** pressing Play (any transport change the runner did not make) cancels. The runner lets the file operation in progress finish, stops, flushes, reopens the owner's project and renames the trigger file so the test does not restart.
  - **Flush:** each run's report must be on the card before the next run starts; a run whose report is not written counts as failed. At the end the runner waits until no report is pending, logs the counts and the size of `TwistedPerf.txt`, and only then shows "Saved. Switch OFF, then take card".
  - **Power:** the instructions tell the owner to switch off before removing the card, at every point where the card comes out.
- **Limit:** whether the Play key reaches the sequencer while the runner's pop-up is shown has not been tried on hardware. Switching off is the fallback, and the instructions say what that risks (only the test's own files).
- **Review status:** Fixed – awaiting review; hardware untested

### TWP-040 An unexpected restart could loop or lose its evidence (review 03)
- **Correction (`ddd4ba9`):**
  - Before each run the runner writes `/PerfBench/STATE.txt`. After an unexpected restart it logs which run was in progress and the size of `/TwistedCrash.txt`, does not repeat that run, and carries on. The restart count is saved at once; after 3 restarts it stops and says so.
  - `/TwistedCrash.txt` is written by the existing crash recorder (appended, never overwritten). The runner never deletes it or `TwistedPerf.txt`.
- **Review status:** Fixed – awaiting review; hardware untested

### TWP-041 REESE distortion constants recomputed for every sample
- **Source:** `core/synth/engines/ReeseSynthVoice.cpp` `distort()` (baseline lines 552–574)
- **Evidence:** In crush mode a `std::pow` per sample; in every mode a division per sample for the level compensation. The values depend only on two settings.
- **Proposed correction (`bcc4c28`, `perf/p1-synth-engines`):** the same expressions are evaluated once per block and passed to the per-sample code.
- **DSP comparison:** 1 170 cases (10 presets × 4 distortion types × 3 amounts, plus off; 3 notes × 3 velocities), 119.8 M samples, **bit-exact** on the host (CI run 47012598574).
- **Update timing (review 04):** the constants are worked out once per control tick of 32 samples, where the old code read the two settings for every sample. A setting can only change between ticks: the voice is rendered inside the audio interrupt, and a parameter change comes either from the main loop, which cannot run while that interrupt does, or from the audio interrupt itself between voice renders. So there is no moment at which the old code could see a new value part-way through a tick. One assumption remains: that no higher-priority interrupt changes synth parameters. That path is inside the prebuilt library and could not be read.
- **Automation tests (review 04, CI run 47081452990):** distortion type and amount changed every block, amount stepping through zero (off and on), type, amount and preset changed at different rates, a 10-minute render: all bit-exact. Total 1 194 cases, 222.2 M samples.
- **Measured results:** speed not measured. No claim.
- **Review status:** Candidate – awaiting hardware comparison and review

### TWP-042 The shared scratch buffer has users whose ranges overlap
- **Source:** `externalRamScratchBuff` (768 KB, `core/source/Tracker.cpp:26`)
- **Evidence (code reading, MEMORY_RECOVERY.md §6):** five users start at offset 0.
- **Review 04 analysis:**
  - Every user stops the SD preview player before it takes the buffer (`engine.getSdPlayer()->stop()` at `fProjEdit.cpp:639`, `SynthEditor.cpp:674`, `ptfx_loader.cpp:226`, `ptfx_manager.cpp:64`, `mtAudioExport.cpp:82`).
  - The plug-in code is loaded again each time the Sample Editor screen is entered (`cSampleEditor::start`) and each time an effect is chosen, so a browser used in between does not leave stale code in use.
  - No overlapping live use was found. This is by reading, and depends on which screens can be open together.
- **Runtime check (`9f043d2`, `perf/p2-memory`, profiling builds):** `scratch_buffer_since_boot` in `/TwistedPerf.txt` counts uses per user, uses that find the preview stream still running, and plug-in runs after its code area was reused without a reload. Any non-zero value in the last two would be a real overlap.
- **Severity:** Low on current evidence
- **Review status:** No overlap found; hardware confirmation pending

### TWP-043 The runner's later buffers landed in DTC again
- **Evidence:** CI, `ddd4ba9` profiling build: DTC +352 B over baseline.
- **Correction (`a89491c`):** the remaining buffers moved to external RAM. Profiling build DTC is +64 B over baseline (state variables); release builds are unchanged at +0 B.
- **Review status:** Fixed

### TWP-044 Runner logic had no tests; skipped or interrupted runs could read as done (review 04)
- **Source:** `core/source/TwistedBench.cpp` at `a89491c`
- **Evidence:** Review 04. The runner had only been compiled. Its end-of-run line counted "runs ok" and "runs failed", so a cancelled or interrupted test left runs that were neither.
- **Correction (`f7020c6`, merged build `edea604`):**
  - All decisions moved to `TwistedBenchCore`, which has no firmware dependency. `TwistedBench.cpp` is now only the firmware's side of a `Host` interface.
  - `tools/perf/test_bench_runner.cpp` drives the same code with a mock SD card and mock firmware: 248 checks in 12 groups (below), run in CI under AddressSanitizer and UndefinedBehaviorSanitizer.
  - Every planned run ends in exactly one state: ok, failed, interrupted, skipped or not-written. Only "every run ok" is a pass. The per-run table is written to `RunLog.txt`.
  - A write the runner depends on (log, marker, state file) failing stops the test, and is not a pass.

| Test group | What it shows |
|---|---|
| 01 clean smoke test | Pass file names the firmware build; only the runner's own folders are written; owner project reopened |
| 02 existing project protection | A `Projects/PerfBench` folder without the marker, or unsaved work: nothing is built or saved |
| 03 smoke-test gating | No pass, a pass from another build, or a failed smoke test: full plan refused. Both trigger files: the full plan is held and does not start after a power cycle |
| 04 cancellation | Cancel in each of the 11 processing states: ends cancelled, nothing counted ok that did not finish, reports flushed, owner project reopened, does not restart |
| 05 failed project creation | New, import and save failures, a missing sample, a refused save, a project that will not open: those runs are failed, the test is not a pass |
| 06 SD card write failures | Log, marker or state file cannot be written: refuses or stops |
| 07 interrupted report writes | A report that never reaches the card: waited for 60 s, run marked not-written, not a pass; a dropped or lost report: not a pass |
| 08 recovery firmware validation | Missing, wrong hash or unreadable: nothing runs |
| 09 unexpected restart | The interrupted run is marked, not repeated, crash file untouched; stops after 3 restarts |
| 10 original project restoration | Reopened after a normal end, a cancel and a restart; a failure to reopen is logged |
| 11 report flushing | The final message never appears, and no next run starts, while a report is pending |
| 12 accounting | Failed and skipped runs are never counted ok; "Benchmarks finished" only when all are ok |

- **Mutation checks (local):** ten deliberate faults (marker check off, smoke gate off, interrupted counted ok, no flush wait, full plan not held, unsaved check off, recovery hash ignored, cancel ignored, state-write failure ignored, restart limit off) are each caught by 1 to 55 failing checks.
- **Limit:** the mock stands in for the firmware. The firmware side (`TwistedBench.cpp`, about 250 lines of calls into the file manager, sequencer and profiler) is still untested on hardware (TWP-035).
- **Review status:** Fixed – awaiting review

### TWP-045 The smoke test led into the full plan after a power cycle (review 04)
- **Evidence:** Review 04 asks for a smoke-only configuration that cannot proceed into the full suite without owner action.
- **Correction (`f7020c6`):**
  - The package's card folder contains `SMOKE.txt` only. The full plan is in a separate folder, `5_FULL_RUN_ONLY_AFTER_SMOKE_PASSED`, and CI fails the package if `RUN.txt` is in the card folder.
  - If the firmware finds both files, it runs the smoke test and renames the full plan to `RUN_HELD.txt`.
  - A smoke pass counts only for the same firmware build (the pass file carries the build tag).
- **Test requirements:** group 03 above.
- **Review status:** Fixed – awaiting review

### TWP-046 JUNO candidate: the phase can differ by one unit in the last place at rounding ties
- **Source:** `perf/p1-synth-engines`, `phaseToFloat` and the fixed-point chorus phase
- **Evidence (review 04 validation, CI run 47081452990):** the old and the new chorus tick were run side by side.
  - Arbitrary start times, from a millisecond to about 6 days of running, all three chorus rates, 3.9 M ticks: **0 of 126 M** phase values differ.
  - Start times chosen so that the phase after a wrap lands on exact multiples of the step (the worst case for rounding): 72 083 of 18 M differ, each by one unit in the last place of the float. Largest difference 2.3 × 10⁻¹⁰ of a cycle.
- **Cause:** the old code keeps the phase in a double and subtracts 1.0 at the wrap, which rounds at 2⁻⁵³. The new code keeps 64 fractional bits and does not round there. At an exact tie the two then round the float differently.
- **Size of the effect:** the chorus delay moves by at most 320 × 2.3 × 10⁻¹⁰ ≈ 7 × 10⁻⁸ of a sample. The rendered comparisons (637 cases, 240.9 M samples, including three 10-minute renders, the lowest and highest notes, and the chorus mode switched while playing) show no differing sample.
- **Decision needed:** this is not a change anyone could hear or measure in the output, but it is not strictly identical arithmetic in the constructed worst case. Recorded so that the reviewer and owner accept or reject it knowingly.
- **Review status:** Measured; decision open

### TWP-047 SUB fold drive calls `fmod` for every sample
- **Source:** `core/synth/engines/SubSynthVoice.cpp` `drive()`, fold type
- **Proposed correction (`28c1b12`, `perf/p1-synth-engines`):** `fmod(d, 4T)` is `d` itself when |d| < 4T, so the library call is made only for larger values.
- **DSP comparison:** 1 541 cases, 236.9 M samples, bit-exact, including drive, drive type, crush and preset automated while playing.
- **Coverage note:** a deliberately wrong threshold was *not* caught by the renders: with every setting tried, the signal into the fold never reached 4T. So the renders exercise only the fast path. The two forms of the expression were therefore compared directly for 60 M values of every magnitude and sign, the edges and the special values: 0 differ.
- **Other findings in SUB:** the rest of its per-sample loop already uses values worked out once per control tick. No other candidate was found by reading.
- **Review status:** Candidate – awaiting hardware comparison and review

### TWP-048 Glide time worked out in double precision
- **Source:** `core/libs/Audio/play_memory.cpp:570, 1271, 1291`
- **Proposed correction (`86ed54f`, `perf/p3-sample-playback`):** `glideMsToSamples()`: `(ms × 441) / 10` in whole numbers.
- **Evidence:** all 65 536 possible inputs give the same sample count as both old expressions (CI run 47081636322).
- **Value:** small. It runs once per note, not per sample.
- **Review status:** Candidate – awaiting review

### TWP-049 `-O3` on four engine files: size cost known, speed unknown
- **Source:** `perf/p4-compiler-dsp` (`a280afc`), CI runs 47081743172 (as built today) and 47081758489 (`-O3` on `JunoSynthVoice.cpp`, `ReeseSynthVoice.cpp`, `SubSynthVoice.cpp`, `ChiptuneSynthVoice.cpp`)
- **Evidence:** Tracker+ flash +7 616 B; ITC, DTC and OC unchanged (these engines' render code is in flash). Render function sizes: REESE 6 104 → 8 136 B, Chiptune 5 896 → 6 046 B, SUB 5 228 → 5 208 B, JUNO 3 916 → 3 990 B.
- **Decision:** nothing adopted. Whether `-O3` is faster here is unknown until E07, E08, E10 and E11 are run on both builds. The mechanism refuses unsafe floating-point options.
- **Review status:** Experiment recorded

### TWP-050 The SD stream's service gap was not measured
- **Source:** `core/source/Tracker.cpp` main loop (three `engine.updateSdStream()` calls per pass)
- **Correction (`2233966`, `perf/p5-scheduling`, profiling builds):** `sd_stream_gap` in `/TwistedPerf.txt`: the longest and mean time between two services. That gap, set against how much audio the stream buffers hold, is what would justify any scheduling change.
- **Decision:** no scheduling change is made without these figures.
- **Review status:** Instrumented

### TWP-051 CRAFTY's delay line runs when its mix is zero
- **Source:** `core/synth/crafty/cr_synth.c:690–711`
- **Evidence:** CRAFTY's other effects (EraCrush, phaser, chorus, reverb, OTT, distortion) already return at once when switched off. The delay always reads, filters and writes its line.
- **Why it is not a simple candidate:** skipping it while the mix is zero would change what is heard when the mix is turned up again (the line would hold older audio). That is a behaviour change, so it needs the owner's decision, not just a comparison.
- **Review 08 investigation:** review 08 asks that delay state, tails and later automation are preserved, and that necessary internal processing is not bypassed. Per sample the delay does six things: glides its time, reads the line, low-passes and high-passes the read value, writes input plus feedback into the line, and mixes. Every one except the final mix feeds state that is heard when the mix is raised again. The mix itself is one multiply and one add, and even removing that would not be bit-exact (signed zero). **There is nothing to save here within those rules.** Closed without a change.
- **Review status:** Open

### TWP-052 Diagnostic firmware does not start on the Tracker+ (IR-013)
- **Source:** `core/source/Profiler.cpp` and `core/source/TwistedBench.cpp` at `edea604` (`__BSS(EXTERNAL_RAM)`; `TwSha256 hasher` with a constructor)
- **Evidence:** owner's hardware report: after installing `TrackerPlus_PERF_edea604.ptf` the unit showed a black screen and nothing lit; v1.20.1 was restored with the reset button. Binary audit (CI runs 48139436832 and 48139465290): the failed image zeroes 25 348 B at `0x80000000` in the reset handler and runs a constructor that writes external RAM, both before `main`; v1.20.1 does neither. The SDRAM controller is set up in `main`.
- **Severity:** Critical
- **Cause:** probable, not proven on hardware. Full investigation: **IR-013_STARTUP_FAILURE.md**.
- **Introduced by:** the developer, when profiler and runner data were moved from fast RAM to external RAM (TWP-032 and the profiler's windows before it).
- **Correction (`fix/ir-013-startup`, `15ec684`):** all of it `__NOINIT`, cleared by hand after start-up; no constructor on external RAM objects. Three build levels A, B, C for stepwise hardware checking, with a boot-stage trace.
- **Test requirements:** independent review, then builds A → B → C on the owner's unit. `/TwistedCrash.txt` from the card first, which needs no flashing.
- **Measured results:** CI only. External RAM `.bss` 0 B in all corrected images; start-up audit passes; host tests pass.
- **Review status:** Awaiting review. **Owner flashing suspended.**

### TWP-053 Nothing checked what runs before `main` (IR-013)
- **Evidence:** TWP-052 passed every build, host test and package check.
- **Correction (`15ec684`):** `ASSERT` in the i.MX linker script that external RAM `.bss` and `.data` are empty; `tools/perf/startup_audit.py` run by CI as a gate, which also traces every static constructor for external RAM use. Constructors unchanged from v1.20.1 are reported but tolerated.
- **Limits:** the constructor trace is a straight-line register trace of each constructor and its direct calls. It is a strong check, not a proof.
- **Review status:** Fixed – awaiting review

### TWP-054 A fault before the display starts gives an endless, silent restart loop (IR-013)
- **Source:** `platforms/imx/source/TwistedCrash.cpp` (records, then restarts); watchdogs disabled in `SystemInit`
- **Evidence:** code reading. A fault that happens again on every start, before anything is shown, restarts for ever. A hang is not restarted at all.
- **Severity:** Medium (the owner sees a dead unit and has nothing to go on; recovery by the reset button still works)
- **Proposed correction:** none yet. A loop breaker would be new code in the earliest start-up path. The boot-stage trace (`TWISTED_BOOT_TRACE`) gives evidence for stages inside `main`.
- **Review status:** Open

### TWP-055 No programme build had ever been started on a Tracker (IR-013)
- **Evidence:** the review 05 submission listed the runner and the package as untested on hardware. It did not state the wider fact that no build from any programme branch, profiling or release-flag, had ever been started on a unit. The owner's first flash was therefore also the first start-up test.
- **Correction (process):** the first hardware step for any branch is the smallest build (A) as a start-up check. The hardware instructions say what a failed start looks like, how to recover, and what to send back. Every submission states plainly which builds have and have not been started on hardware.
- **Review status:** Process corrected

### TWP-056 The crash recorder's full RAM record never passed its own check
- **Source:** `platforms/imx/source/TwistedCrash.cpp`, `twCrashCapture` (in v1.20.1 too)
- **Evidence:** host test T7 (`tools/perf/test_crash_trace.cpp`) failed when first written. The record's check word was computed while the magic word was still zero, and the magic word was set afterwards. At the next start the check, which covers the magic word, could never match. Only the short copy in the SNVS registers was ever used.
- **Consequence:** every `/TwistedCrash.txt` entry written so far has `bfar 00000000`, `sp 00000000` and a shortened step list, whatever happened. **This applies to any entry the owner's card holds from 8 December:** it can show `pc`, `lr` and `cfsr`, but not the fault address.
- **Correction (`1a0fb5d`, `fix/ir-013-startup`):** magic word set before the check word. One-line reorder. v1.20.1 is not changed.
- **Limit:** the full record lives in RAM that the bootloader may reuse during a firmware update; then the short copy is still what is reported.
- **Review status:** Fixed – awaiting review

### TWP-057 Test failures did not reach the CI conclusion; the DSP check could not fail
- **Source:** `tools/perf/build_reports.sh` (ended with `exit 0`; tests ran inside it); `tools/perf/dsp/run_dsp_checks.sh` on P1 (`compare_engine.py ... | grep -v ... || STATUS=1`)
- **Evidence:** review 06 item 5; code reading. The `||` tested `grep`, which succeeds whenever it prints a line. A "NOT BIT-EXACT" verdict left the status at 0 and the script printed "overall: PASS".
- **Effect on past results:** none found. Every DSP verdict reported in reviews 04 and 05 was read from the log line "verdict: BIT-EXACT" for each engine, not from the script's status. But the gate was not a gate.
- **Correction:** `tools/perf/mandatory_tests.sh` and a workflow step that fails; `${PIPESTATUS[0]}` in the DSP script. Shown by three deliberate-failure CI runs (REVIEW_06_PREFLIGHT.md §5).
- **Review status:** Fixed – awaiting review

### TWP-058 Boot trace: evidence handling and timer
- **Source:** `TwistedCrash.cpp`, `PlatformTrackerIMX.cpp` at `15ec684`
- **Evidence:** review 06 items 1 and 2. Both concerns were correct: a stage mark could be written over the registers after a waiting record had been taken into RAM only, and "finished" was `millis() > 5000`, which is uptime.
- **Correction (`1a0fb5d`):** REVIEW_06_PREFLIGHT.md §1 and §2. 33 host checks; six deliberate faults each caught.
- **Review status:** Fixed – awaiting review

### TWP-059 Start-up audit missed a write made through a tail call
- **Source:** `tools/perf/startup_audit.py` at `1a0fb5d`
- **Evidence:** defective test image 5 passed the audit (CI run 48149670469).
- **Correction (`7d78123`):** a branch to another function's entry counts as a call; calls are followed three levels deep. Image 5 now fails the gate (run 48151565756); the shape is a self-test case.
- **Limit:** calls through pointers and virtual functions are not followed.
- **Review status:** Fixed – awaiting review

### TWP-060 Compiler experiment: `-fno-math-errno` on four engine files
- **Source:** `perf/p4-compiler-dsp`, CI runs 48147671264 (as built), 48147683363 (`-fno-math-errno`), 48147740063 (`-fbuiltin -fno-math-errno`), all at `bb0e1b3`, files `JunoSynthVoice.cpp`, `ReeseSynthVoice.cpp`, `SubSynthVoice.cpp`, `ChiptuneSynthVoice.cpp`
- **Evidence (static, whole Tracker+ image, call sites):**

| | As built | `-fno-math-errno` | `-fbuiltin -fno-math-errno` |
|---|---|---|---|
| `lroundf` | 402 | 38 | 38 |
| `powf` | 80 | 61 | 61 |
| `expf` | 64 | 47 | 47 |
| Other maths calls (`roundf` 21, `sinf` 14, `log10f` 12, `fabsf` 12, …) | unchanged | unchanged | unchanged |
| Flash | 2 301 748 B | 2 301 076 B (−672) | 2 295 124 B (−6 624) |
| JUNO render function | 3 916 B | 3 792 B | 3 784 B |
| REESE render function | 6 104 B | 5 856 B | 5 864 B |
| ITC, DTC | unchanged | unchanged | unchanged |

- **What the option does:** it tells the compiler that maths functions do not set `errno`. `lroundf` then becomes one FPU instruction instead of a library call, and repeated calls of `powf`/`expf` with the same arguments are merged. It is not one of the value-changing options (the workflow still refuses those).
- **Not shown:** that the output is identical on the Tracker. In-range `lroundf` is the same by definition; out-of-range or NaN inputs may differ between the instruction and the library. The host comparison cannot settle this, because the host uses a different maths library in both builds.
- **Not shown:** any speed change.
- **Decision:** nothing adopted. Needs the owner's ruling on whether a per-file `-fno-math-errno` is acceptable under "no unsafe floating-point optimisations", and then E07, E08, E10, E11 on hardware with a loopback comparison.
- **Also learned:** the firmware is built with `-fno-builtin`. In C++ engine code that matters little (the standard library's own forms are still expanded); the whole image has only 12 `fabsf` and 2 `sqrtf` call sites. The stand-out is `lroundf`, 402 sites.
- **Review 07:** bounded per-file experiments approved, subject to errno analysis, numerical validation and DSP comparisons. Done as far as the host allows: REVIEW_07_STATUS.md §4. `lroundf` against the inline instruction, every float value: 0 differ (CI 48169054273); the linked library routine's disassembly matches the tested transcription.
- **Review status:** Experiment recorded

### TWP-061 CRAFTY: ladder/303 gains and LO-FI division per sample
- **Source:** `core/synth/crafty/cr_filter.c` `cr_filt_run` (ladder and 303 branches); `core/synth/crafty/cr_synth.c` `cr_synth_render` (LO-FI modifier)
- **Evidence:** code reading. For every sample the 303 formed `G × 1.08`, `G × 0.94`, `G × 0.9` and `1 + k × 0.3`; the ladder formed `1 + k × 0.35`. `G` and `k` change only in `cr_filt_set`, once per control tick of 16 samples. LO-FI divided by a step count that is always a power of two (256 … 8).
- **Proposed correction (`fbc0960`, `perf/p1-synth-engines`):** the four products are stored by `cr_filt_set` (four more floats in `cr_filt_t`); LO-FI multiplies by the reciprocal, which for a power of two is the exact quotient.
- **DSP comparison:** see REVIEW_07_STATUS.md §5. Cases: all 64 presets; 12 filter types × 2 resonances and 16 modifiers × 3 amounts on 8 presets; 3 notes × 3 velocities each; the lowest and highest notes; automation of cutoff, resonance, filter type, modifier, amount and preset; one 10-minute render.
- **Sensitivity:** three deliberate faults (ladder gain 0.36, 303 stage 1.09, LO-FI reciprocal × 1.0001) each change 26.9 M to 118 M samples (local runs).
- **Size of the gain:** small: a few multiplies and one add per sample per voice for these filter types, one division for LO-FI. CRAFTY's oscillator loop already keeps its per-block values out of the sample loop. **No speed measurement.**
- **Memory:** `cr_filt_t` grows by 16 B; the CRAFTY pool in external RAM grows with it (figure in MEMORY_BUDGET.md §1g). Sample memory is not touched.
- **Review status:** Candidate – awaiting hardware comparison and review

### TWP-062 Wavetable playback loop keeps its counters in object members
- **Source:** `core/libs/Audio/play_memory_wavetable.cpp`, `updateWavetable`, the 128-sample loop
- **Evidence:** code reading. The loop is integer fixed-point. Its position, glide counter, pitch, flags and last sample were members of the player object, read and written through `this` for every sample.
- **Proposed correction (`88cceb8`, `perf/p3-sample-playback`):** they are held in local variables of the same types for the block and stored back once at the end. Same operations in the same order.
- **Comparison (sample-player harness, DSP_VALIDATION.md §2c):** all 687 cases bit-exact against the baseline, including 231 wavetable cases (every window size 32 to 2048, three window positions, interpolation on and off, the window moved every block, tune and fine tune moved, glide to a second note, the lowest and highest notes, a 60-second render).
- **Sensitivity:** two deliberate faults in the new loop (wrap to zero; glide counter not advanced) change 12.97 M and 170 244 samples.
- **Not shown:** that it is faster. Whether the compiler already kept these values in registers has not been checked; the build report now prints the routine's size, but there is no "before" figure from the same report. Needs hardware timing (B-suite wavetable benchmark).
- **Review status:** Candidate – awaiting hardware comparison and review

### TWP-063 Held crash record released on open, not on a verified write
- **Evidence:** review 07.
- **Correction (`ebafd6e`, for Builds B and C):** `twCrashWriteVerified`: opened, every byte accepted, and the file reopened after closing is longer by exactly the report's length. Otherwise the record stays in the SNVS registers.
- **Build A:** unchanged, because it was approved as built. Limit recorded in REVIEW_07_STATUS.md §3.
- **Review status:** Fixed – awaiting review

### TWP-064 Idle sample voices still push a block of zeros through the audio graph
- **Source:** `core/libs/Audio/effect_envelope.cpp:445–456` (`envelopeUpdate`, idle state); `filter_variable.cpp`, `amplifier.cpp`, `mixer.cpp`
- **Evidence:** code reading (review 08: audio graph source investigation). Every node in the graph is updated every block (`AudioStream::update_all`). The filter, amplifier and mixer return early when they receive **no** block. But a sample voice whose envelope is idle allocates a block, fills it with zeros and **transmits it**, so its filter, amplifier and the mixers do run on it.
- **Why it may matter:** with few notes sounding, most of the sample voices are idle, and each still costs a block allocation, a clear and whatever its filter and mixer do with zeros.
- **Why no change yet:** the size of the cost is unmeasured. Sending nothing would also stop the voice's filter from running on silence, so its state would no longer decay between notes; whether anything audible depends on that has to be established first. Not bit-exact by construction, so it needs a decision as well as a measurement.
- **Next step:** measure it. The profiling build's per-node timing (B-suite idle and one-voice benchmarks) will show the cost of idle voices directly.
- **Review status:** Found; unmeasured

### TWP-067 Build B: heap damage after selecting synth instruments (two faults on the unit)
- **Source:** not located. Fault sites: C library `_mallinfo_r` (called from `Profiler::watchMemory`, once a second); `cDisplay::setControlValue` from `cInstrumentEditor::showSynthPatchEditorScreen` (`SynthPatchEditor.cpp:1152`).
- **Evidence:** owner's Build B run (`TrackerPlus_DIAG_d3eacc3.ptf`, SHA-256 `aec9d6c7…17e5`); addresses looked up in a rebuild of that commit whose image hash matched (CI run 48190428871).
  - Hard fault after 138 s: pc `60213d3a` = `_mallinfo_r`, the instruction that reads the next free-list link; bfar `0e2b01d0` is that link. Steps: `32` ×8 (CRAFTY table builds).
  - Memory fault after 265 s: pc `60176fe2` = `cDisplay::setControlValue`, reading the control's virtual table through `43202f05`, which is not an address. The control (`bgLabel`) is a live heap object. Steps: CRAFTY scan, instance, table walk, then the patch editor screen.
  - The 1,718,651,077-byte free-heap figure is the same unchecked walk adding up a damaged list (the heap is 138,752 bytes).
- **What this establishes:** the heap was damaged before each fault. Neither fault site is the cause.
- **What it does not establish:** what did the damage, or whether v1.20.1 has it. The synth, CRAFTY, display and patch editor sources are identical between `1dff845` and `d3eacc3`. Build B adds a once-a-second walk of the free list (read only), the profiler's report writing, and different timing. v1.20.1 never walks the list in normal use, so it would not show the second fault even with the same damage.
- **Open lines:** (1) an allocator call from an interrupt while the main loop is inside the allocator: the C library's lock did nothing, and the prebuilt synth library allocates (29 `operator new`, 35 `operator delete` references); (2) a write past the end of a heap block or through a stale pointer in the instrument-replacement path; (3) stack reaching the heap (needs the stack figure from the owner's `/TwistedPerf.txt`).
- **Correction so far (`18a46e6`, merged into the consolidated candidate `f97436a`):** the allocator's lock is real (interrupts held off for its list work, nesting, state restored); the heap watch follows the free list with every link checked (host-tested, 22 checks) and a damaged list is recorded as its own crash type with the last steps, within a second; allocator calls from interrupts are counted with the interrupt's number; `/TwistedPerf.txt` gains `heap_check` and `clock_check` lines.
- **Not yet shown:** that the crashes are gone. Line (1) is closed by the lock if it is the cause; lines (2) and (3) are not, but will now be reported close to the moment of damage.
- **Review status:** Open – cause not found; hardening built, not yet run on hardware

### TWP-068 Audio interrupt held off for 244.9 ms (Build B measurement)
- **Source:** `core/synth/Synth.cpp` (`setInstrumentType`, `setVoiceCount`, `initPatch`: voices are destroyed and built with the audio interrupt off); caller address is in the owner's `/TwistedPerf.txt`, not yet supplied.
- **Evidence:** Build B `audio_irq_off` maximum 244,878.6 us: about 84 audio blocks with no audio processing.
- **Next step:** identify the caller from the report, then build the new voices before the interrupt is held off and swap them in.
- **Review status:** Measured; fix not started

### TWP-069 The stock firmware runs the processor at 720 MHz
- **Source:** `platforms/imx/config/config.h:4` (`CPU_FREQ 720000000`), `PlatformTrackerIMX.cpp:133` (`mainCpu.setFrequency(CPU_FREQ)`), `Drivers/Cpu.cpp`. From Polyend's source (commit `873a4ec`); not changed by this fork.
- **Evidence:** code reading. `clock_config.c` starts at 528 MHz; `main` then sets the ARM PLL to 12 MHz × 60 with both dividers at 1. `SystemCoreClockUpdate()` reads the registers back, and the profiler takes its cycles-per-microsecond from that, after the change. The cycle counter runs on the same clock, so the profiler's conversion is consistent with the registers.
- **Not yet shown:** the measured rate. Blocks counted against the audio clock give it: `audio_window_ms` ÷ `audio_blocks` should be 2.9025 ms. Needs the owner's `/TwistedPerf.txt`; the next build prints it as `clock_check`.
- **Note for review:** 720 MHz is above the 528/600 MHz that NXP lists for this processor family (to be confirmed against the data sheet and the part marking). The programme's "do not overclock" rule has been kept in the sense that nothing was raised; whether the stock setting should stay is the owner's decision.
- **Review status:** Found; awaiting measurement and decision

#### TWP-067 update: a cause found by code reading (`5f1a3bc`)
- `cInstrumentEditor::showSynthPatchSection` (`SynthPatchEditor.cpp`) fills four 16-entry lists with an engine's sections and then its macros. The section loop stops at 16; the macro loop checked only after writing. CRAFTY has exactly 16 sections, so each time its editor was opened the first macro was written to entry 16: `"M1 Cutoff"` past `sectionNamesBufor`, a pointer past `sectionNamesList`, an int past `sectionIds` (three heap blocks) and a byte past `sectionImgList`.
- Match with the fault: the memory fault read a virtual table through `43202f05`; `"M1 C"` as a word is `4320314d`.
- Same code in v1.20.1 (editor file identical; CRAFTY has 16 sections there too).
- Fix: the macro loop stops before writing when the lists are full. Consequence unchanged from before: CRAFTY's macros do not appear in the section grid (they never validly did). Making room for them is a layout decision for the owner.
- Stack exhaustion: ruled out by the recorded high-water mark, 9,185 of 20,480 bytes.
- Not shown: that this is the only source of heap damage. The allocator lock and the checked heap walk stay in.
- **Review status:** Fix built (`99e10b2`, consolidated candidate); not yet run on hardware. Not classed as resolved.

#### TWP-068 update: callers identified in the Build B image (CI run 48198083451)
- `60197803`: `ProjectOpen::openProjectInit` (`ProjectOpen.cpp:143`, after `stopAudioEngine()`): audio is stopped on purpose while a project opens.
- `6010ab85`: `Synth::setInstrumentType` (`Synth.cpp:283`): `assignPatch` with the audio interrupt off, where the new engine's voices are built.

#### TWP-068 update: `f92b542` diagnostic run (22 Dec, raw log checked)
- Before playback 3,098.1 us, caller `601cf2e7`: `PatchImpl::deserialize` in the prebuilt synth library (matched byte for byte in the packaged image). `WorkspaceProjectLoad.cpp` restarts audio before it loads the synth patches; loading a patch during playback uses the same path.
- In playback 1,546.5 us, caller `00004bf7`: `playerEngine::noteOn` (step FX version), a sample note started outside the audio interrupt (holds from interrupts are not timed). 0 overruns.
- `9254890` (23 Dec, raw log): 1,713.6 us before playback, the same loader (`601cf377`); 0.2 us at most in playback. No synth patch load appears in the playback record, so loading during playback is untested.
- **Review status:** Open – limitation. No fix proposed; the hold is inside the closed library.

#### TWP-067 update: `f92b542` (22 Dec)
- No processor fault in the raw logs; heap check clean, one allocator call from an interrupt (exception 16). The fix has now run in D, E, G, H, `fd914ed` and `f92b542`. Released v1.20.1 still has the fault.
- **Review status:** Fixed in the candidates; closure is ChatGPT's decision.

### TWP-070 CRAFTY Mutate percentage shows only a `2`
- **Source:** `core/interface/instrumentEditor/CraftyLibraryUi.cpp`, `mutShow()` and `mutEncoder()`; `core/libs/NewDisplay/label.cpp`, `setText2()`.
- **Evidence:** failed on the owner's Tracker+. The label keeps a pointer to a local buffer and is drawn after the function has returned.
- **Severity:** Display only; the amount itself is not affected.
- **Review status:** Fixed in `9254890`; ChatGPT's review PASS (23 Dec), built in CI 51208069592, passed on the owner's Tracker+ (23 Dec) (docs/tasks/phase2-fixes-review-2026-12-22.md on `feature/phase2-candidate`)

### TWP-071 SUB2 factory presets not found on the unit
- **Source:** `core/interface/instrumentEditor/SynthPatchEditor.cpp`, `showSynthPatchSection()`.
- **Evidence:** failed on the owner's Tracker+. SUB2's first section tile, which holds Preset, has a blank label because the grid only knows certain section names. The 128 names and the range are correct in a host run of the engine.
- **Not yet shown:** that the blank tile is what the owner met. The Load screen lists saved patches only and would also show none.
- **Owner, 22 Dec:** the screens were clear on both SUB and SUB2. SUB's first tile was labelled, so the blank tile does not explain it; the Load screen (saved patches only) would.
- **Review status:** Labels fixed in `9254890`; preset access and labels passed on the owner's Tracker+ (23 Dec). Save and reload of a SUB2 preset was not named in the results

### TWP-072 CRAFTY popups keep a pointer to local text
- **Source:** `CraftyLibraryUi.cpp`: bank import, Library preview and Save As messages; `interfacePopups.cpp` keeps the pointer.
- **Evidence:** code reading. Not reported by the owner.
- **Review status:** Fixed in `9254890`; ChatGPT's review PASS (23 Dec), built in CI 51208069592, not named in the 23 Dec hardware results

### TWP-073 CRAFTY Mutate: the Save As label is centred on the button's edge
- **Source:** `CraftyLibraryUi.cpp`, `mutShow()`: label 5 at x = 400 instead of 450.
- **Evidence:** the owner's Tracker+ (23 Dec); 30 of the text's 55 pixels lie outside the button.
- **Review status:** Approved by the owner; fixed in `9f85409`, reviewed (PASS, 23 Dec), built in CI 51398627006, hardware check to come (docs/tasks/phase2-crafty-review-2026-12-23.md on `feature/phase2-candidate`)

### TWP-074 CRAFTY Save As does not keep wavetable files
- **Source:** `CraftyLibrary.cpp`, `makeEntry()`: files are counted as one missed value and dropped.
- **Evidence:** the owner's warning, "1 value can't be kept" (23 Dec). On a factory or Library preset nothing else can cause it (host test, 1,280,000 parts, 0 not exact). A user preset can also miss an in-between value or its arp pattern.
- **Review status:** Approved by the owner; fixed in `9f85409` with bank version 2, reviewed (PASS), hardware check to come (same document). Whether the owner's patch uses a wavetable file is being checked

### TWP-075 CRAFTY Library refuses a part whose modulation slot aims at its own source
- **Source:** `CraftyLibrary.cpp`, `makeEntry()`, and `entryOk()` in `CraftyBanks.cpp`. Present in `f92b542` and `9254890`.
- **Evidence:** host test. Save As answers "Bank has a damaged preset"; the bank is unharmed. The engine plays such a slot as no target.
- **Review status:** Approved by the owner; fixed in `fc60c05`: the saved copy holds the slot as no target. Output bit-identical in 1,280 cases; invalid banks still refused. Reviewed (PASS), hardware check to come (docs/tasks/phase2-crafty-review-2026-12-23.md on `feature/phase2-candidate`)

#### TWP-073, 074, 075 update: `fc60c05` on the owner's Tracker+ (23 Dec, raw performance log checked)
- Save As and Random Save As work; Random presets appear in Library → My Presets. 383,721 playback blocks, 0 overruns, late callbacks, allocation failures or streaming underruns; stack 9,549 of 20,480 B.
- **Unverified:** wavetable recall after a restart and missing-file handling (TWP-074); a slot aimed at its own source (TWP-075); label position (TWP-073) not named. (docs/tasks/phase2-fc60c05-hardware-2026-12-23.md on `feature/phase2-candidate`)

### TWP-076 Some synth patches sound quiet compared with samples
- **Source:** `core/synth/Synth.h` (`kGainDefault = -9`), engine output levels, `mtSequencer.cpp` `getInstrumentVelo()` (synths: 100).
- **Evidence:** owner's report; host renders of all 242 factory presets of the six fork engines (docs/tasks/phase2-fc60c05-hardware-2026-12-23.md on `feature/phase2-candidate`). Median peak after the default part volume: −15 to −16 dBFS (SUB, SUB2, REESE, CRAFTY), −27 (JUNO), −23 (DX7); a sample at its defaults is at unity.
- **Not shown:** which of the owner's patches are quiet, and at what part volume.
- **Review status:** Measured; no fault found, no change made or proposed. A change to any level needs the owner's approval

### TWP-077 Long main-loop delays recorded
- **Source:** `TrackerImpl::update()`; button and encoder handlers called from `updateHardware()`; `cFileManager::update()`; `VoiceStreamManager.h` (`kRingFrames`).
- **Evidence:** `fc60c05` raw log (23 Dec). In playback: 1,042 ms in `interface`, 792 ms outside the timed update, 592 ms and 110–141 ms in `file_mgr`. Stopped: 535–582 ms, project load, as in earlier builds. 0 overruns, late callbacks and underruns.
- **Not shown:** which actions caused them (candidates: Mutate's DC check, Save As, patch or preset loading, autosave).
- **Risk:** streamed samples are refilled by the main loop and hold 371 ms. The log does not show a stream playing during the long stalls, so they are untested together.
- **Next step:** ChatGPT's ruling (docs/tasks/phase2-fc60c05-hardware-2026-12-23.md on `feature/phase2-candidate`). No fix proposed.
- **Review status:** Open – risk

#### TWP-068 update: `fc60c05` (23 Dec, raw log checked)
- Patch loading during playback: holds of 2,782 and 2,074 us, caller `601cff1f` (the loader's `601cf377` moved by this build's 2,984 B growth; not looked up in the symbols). Also 2,277 us from `60111cfd`, not identified. Longest gap between blocks 3,971 us; 0 late callbacks.
- **Review status:** Open – limitation, as before

#### TWP-074, 075 update: owner's checks of `fc60c05` (23 Dec)
- TWP-074: wavetable preset recalled after a restart with the same sound and file. Missing-file handling not run: the owner will not rename files on his card; host tests only, ChatGPT to rule.
- TWP-075: LFO 1 aimed at LFO 1 Rate saved, reloaded and sounded the same.
- The production image runs normally (owner). MIDI clock not tested yet.

#### TWP-077 update: second `fc60c05` session (24 Dec, as reported by ChatGPT; logs not seen by Claude)
- Long streamed WAV passed; 250,960 playback blocks, 0 overruns, 0 underruns. SD service gaps of about 800 ms in playback; one 84.7 % CPU peak outside playback.
- **Review status:** Acceptance passed; open as a documented risk, not proof of safety in every case

### TWP-078 CRAFTY wavetable files look missing during a re-scan
- **Source:** `core/synth/engines/CraftyTables.cpp` `service()` clears `present[]` at the start; `isPresent()`, `step()`; `serviceFileTables()` in `CraftySynthVoice.cpp`.
- **Evidence:** host run of the firmware's file at `fc60c05`: until its folder is read again, a file is reported absent and one step back goes to Off. By reading: a load due then falls back to the bank and is not retried. The same code is in v1.20.1.
- **Not affected:** saving presets and finding their files (`CraftyTableRefs.cpp`).
- **Not known:** how often it happens on the Tracker.
- **Review status:** Open; fix proposed with TG-111 (docs/tasks/tg-111-crafty-wavetable-browser-proposal.md on `feature/phase2-candidate`), not authorised

### TWP-079 A damaged wavetable index can swap wavetables in projects
- **Source:** `core/synth/engines/CraftyTables.cpp`: `saveNew()` ignores the result of each write; `loadIndex()` accepts a last line without a line end.
- **Evidence:** host run of the firmware's file at `fc60c05`: with the last line cut short, the next name is joined to it. After two restarts the numbers 4 and 5 played each other's files.
- **Affected:** projects and synth patches (they store numbers). Library banks store paths and are not.
- **Cause needed:** full card, card error, or a file edited by hand. A power cut alone should not do it (from the code, not tested).
- **Not seen on the Tracker.**
- **Review status:** Open; for ChatGPT's ruling (docs/tasks/tg-111-development-plan.md on `feature/phase2-candidate`)

#### Rulings of 24 December 2026 (ChatGPT; text in TASK.md on `feature/phase2-candidate`)
- `fc60c05` accepted as release candidate, `fd914ed` accepted. TWP-067 and IR-013 (TWP-052 to 055) closed for the candidate; the fault in v1.20.1 stays documented.
- Stack: 7,272 B static chain is an exception for this candidate only; the 6,144 B limit stays.
- TWP-077: hardware acceptance passed; SD delay risk stays open. TWP-078 confirmed.
- MIDI clock in and out: untested, waived by Jamie for this release.
- TWP-016: still open. The release plan (docs/tasks/phase2-release-plan-v1.21.0.md) needs the protected recovery copy first.
- TWP-016 (25 Dec): checked copies of v1.20.1 on branch `recovery-files/v1.20.1` `2258276`; `release/1.21.0` `292823a` removes publishing on push. Open until that is on `main`.
- TWP-080 (29 Dec, new): the sequencer tick starts the next pattern's load, and with it the end of a running autosave, from the audio interrupt (`loadWorkspacePattern`). Possible hang or damaged autosave state. In v1.20.1 and v1.21.0 (`ca2a076`), from Polyend's base; never reported by the owner. Fixed on `feature/ce-1.1-port` (Polyend 15c3d23b); not yet on hardware.
- TWP-081 (29 Dec, new): the Sample Editor and Auto Slice of a streamed sample work in the last 15 MB of the sample memory. With more than about 43 MB of samples loaded, other instruments' samples lie there: they are overwritten, and play wrong until the project is opened again. The files on the card are not harmed. Found by reading; in Polyend's source and in v1.20.1 and v1.21.0; never reported by the owner. Fixed on `feature/milestone-2` (`6054e2e2`): leaving the Sample Editor or Break Lab reads the samples again, and is refused when that cannot start; Auto Slice no longer uses that memory. `feature/milestone-1` has only the first part: no release from it alone. Not yet on hardware.
- TWP-082 (29 Dec, new): after an edited sample is saved, all instruments are read back from the card. A change to another instrument in the ten seconds before (the autosave's interval) was undone. Found by reading; same versions; never reported. Fixed on `feature/milestone-1`; not yet on hardware.
- TWP-083 (29 Dec, new): on an exFAT card (64 GB and larger), a power cut at the wrong moment while a file is written leaves a half-written folder entry. FatFs stops there, so the rest of that folder can't be listed and nothing new can be saved in it, on the Tracker; the files are not lost. 4 of 545 cuts in the test. In v1.20.1 and v1.21.0, from the base; never reported by the owner. Fixed on `fix/exfat-half-written-entry` `1ea1adc4` (the entry is passed over) and in `feature/milestone-3`; not yet on hardware.
- TWP-084 (30 Dec, new): streamed samples lose the end of their right side. The left side drives the stream and closes it, or starts the next note, within its block; the right side, worked out after it, then finds nothing: up to one block (2.9 ms) missing at the end of the sample, at the end of the release and when a streamed note is cut off by the next. After a gap in the stream only the left side fades in. In every version with streaming, v1.21.0 included; mono samples too. Correction approved by Jamie (30 Dec): `feature/stream-stereo-fix` `72902424`, docs/tasks/milestone-5.md; not in v1.22.0.
