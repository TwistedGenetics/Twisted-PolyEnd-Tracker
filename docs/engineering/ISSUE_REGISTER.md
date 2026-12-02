# Issue Register (consolidated)

This register covers three sources:
- the developer's own findings, **TWP-xxx** (canonical IDs)
- the findings of independent review 01, **IR-001 to IR-008**
- the independent register **PT-001 to PT-034**, which **has still not been received** by the developer. Its column below stays empty until it is. Each PT item will then be mapped to an existing TWP item, or added as a new one, so that nothing is duplicated.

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
| TWP-016 | Recovery provenance | Additional req. 7 | ? | Open – owner action |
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
| TWP-030 | JUNO chorus phase in software double per sample | Review 02 (P1) | ? | Open (candidate H-01) |
| TWP-031 | SDRAM recovery target cannot be met without sample memory | Review 02 (memory) | ? | Owner decision |
| TWP-032 | Benchmark runner buffers landed in DTC | (found in CI) | ? | Fixed |
| TWP-033 | Stock engines are a prebuilt proprietary library | Review 02 (P1) | ? | Constraint |
| TWP-034 | Wavetable engine type not selectable | Review 02 (engine suite) | ? | Recorded; E-suite is E01–E12 |
| TWP-035 | Benchmark runner not yet run on hardware | Review 02 (P6) | ? | Open risk |
| TWP-036 | MK66 build break: no `NVIC_GetEnableIRQ` | (found in CI) | ? | Fixed |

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
- **Proposed correction:** P1 candidate. Advance the phase in float and re-synchronise it once per block from the double time. This is not bit-exact, so it needs a DSP_VALIDATION comparison and owner listening.
- **Test requirements:** E11 (JUNO) before and after; render comparison.
- **Measured results:** None.
- **Review status:** Open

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
- **Review status:** Open risk

### TWP-036 MK66 build break: `NVIC_GetEnableIRQ` missing
- **Source:** `platforms/mk66/source/interruptsControl.cpp`
- **Evidence:** CI run 46897338682 failed (Original Tracker); the MK66 CMSIS header has no `NVIC_GetEnableIRQ`.
- **Severity:** Build
- **Correction (`4e24c62`):** reads the NVIC Interrupt Set-Enable register directly. All three products build in CI.
- **Review status:** Fixed
