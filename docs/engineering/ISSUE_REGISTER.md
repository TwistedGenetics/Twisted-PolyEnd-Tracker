# Issue Register

These issues were found by the developer (Claude) during Phase 0 and Phase 1. The independent register PT-001 to PT-034 has not been received. When it arrives, each TWP item will be mapped to the matching PT item, or marked as new.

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

### TWP-003 Profiler deadline uses a fixed 44100 Hz and a fixed block length
- **Source:** `core/source/Profiler.h:43-44`
- **Evidence:** The Original Tracker (MK66) runs at 44117.647 Hz, and the block length the callback receives is ignored.
- **Severity:** Low (error ≈ 0.04 % on MK66, but the method is wrong)
- **Proposed correction:** The period is computed from the platform sample rate and the actual `length` passed to `updateAudioBuffers`.
- **Test requirements:** Host test checks the period is 1 741 497 cycles at 600 MHz, 128 samples, 44100 Hz.
- **Measured results:** Host test passes.
- **Review status:** Fixed – awaiting review

### TWP-004 Profiler data read and reset from the main loop without protection
- **Source:** `Profiler.cpp:99-104` (reset), `:136-145` (read and `tempMax` reset)
- **Evidence:** The audio interrupt writes the fields while the main loop reads them field by field and also writes `tempMaxSampleUs = 0` and the reset values. A block that lands mid-read gives a torn snapshot (for example an average from one block and a count from another). A reset can be half-applied.
- **Severity:** Medium (wrong figures; misleading during tuning)
- **Proposed correction:** The audio interrupt is the only writer. The main loop reads through a sequence counter (seqlock) and asks for resets with flags, which the interrupt applies.
- **Test requirements:** Host test case 9 (reader refuses a mid-write snapshot). Hardware: hold the Config screen open during B03 and check the figures are steady.
- **Measured results:** Host test passes.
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
