# Memory Budget

Figures come from the linker's `-print-memory-usage` in CI (GNU Arm 10.3-2021.10).

| Build | Commit | CI run |
|---|---|---|
| Baseline | `23f2099` (= `1dff845` + build reports only) | 46883874614 |
| Phase 1 release build (review 01) | `27e1349` | 46883879854 |
| Phase 1 profiling build (review 01) | `27e1349` with `TWISTED_PERF` | 46883885286 |
| **Review 02 release build** | `74098ae` | 46888389562 |
| **Review 02 profiling build** | `74098ae` with `TWISTED_PERF` | 46888395621 |

Section 1 gives the `27e1349` figures that went to review 01. Section 1a gives the current `74098ae` figures.

## 1. Tracker+ (IMX RT1051)

| Region | Size | Baseline used | Baseline free | Phase 1 release | Δ | Phase 1 profiling | Δ |
|---|---|---|---|---|---|---|---|
| SRAM_ITC (fast code) | 131 064 B | 127 656 B | **3 408 B** | 127 680 B | +24 B | 127 680 B | +24 B |
| SRAM_DTC (data, heap, stack) | 360 448 B | 352 572 B | **7 876 B** | 352 604 B | +32 B | 352 612 B | +40 B |
| SRAM_OC | 32 768 B | 27 212 B | 5 556 B | 27 212 B | 0 | 27 212 B | 0 |
| EXTERNAL_RAM (SDRAM) | 64 MB | 67 069 416 B | 39 448 B | same | 0 | same | 0 |
| QSPI_FLASH | 16 192 KB | 2 300 284 B | 14.2 MB | 2 301 388 B | +1 104 B | 2 306 772 B | +6 488 B |

Where the Phase 1 release costs come from:
- **ITC +24 B:** the counter increments in `AudioStream::allocate` and `VoiceStreamManager::getSample`, which already live in ITC (`AUDIO_CORE_RAM`).
- **DTC +32 B:** the counter block (28 B) plus alignment.

Within DTC, the main layout is:
- heap: fixed 0x21E00 = 138 752 B (`_HeapSize`)
- then a 0x5000 = 20 480 B `.heap2stackfill` reserve
- main stack: 20 480 B (`_StackSize`), placed at the very top of DTC

The stack's 20 KB covers the last 12.6 KB of the reserve plus the 7.9 KB the linker reports as "free". The first 7.9 KB of the reserve, between the heap and the stack base, is the only slack a too-deep stack has before it overwrites the heap, and it is always the same size as the "free" figure. So the "free" DTC is not spare room:
- Every byte added to DTC `.bss` or `.data` moves the heap and the reserve up and shrinks that slack.
- The link fails once the 7.9 KB is gone.

Heap and stack use at run time come from the profiling build: `heap_free_min_bytes` and `stack_high_water_bytes`. The profiling build also allocates, from the heap, a 1 604 B histogram, plus a 3 072 B report buffer while a report waits to be written.

### 1a. After review 01 corrections (`74098ae`, CI runs 46888389562 / 46888395621)

Perf data was moved out of DTC (review 01, additional requirement 3):
- the counters went to SRAM_OC
- the profiling windows and report slots went to external RAM `.bss`

| Region | Baseline `23f2099` | Release `74098ae` | Δ vs baseline | Profiling `74098ae` | Δ vs baseline |
|---|---|---|---|---|---|
| SRAM_ITC | 127 656 B (free 3 408 B = 3.33 KiB) | 127 688 B | **+32 B** (free 3 376 B = 3.30 KiB) | 128 064 B | +408 B |
| SRAM_DTC | 352 572 B (margin 7 876 B = 7.69 KiB) | 352 572 B | **0 B** | 352 580 B | +8 B |
| SRAM_OC | 27 212 B | 27 244 B | +32 B (counters) | 27 244 B | +32 B |
| EXTERNAL_RAM | 67 069 416 B (free 39 448 B) | same | 0 | 67 079 496 B | +10 080 B (windows 3 888 B, report slots 6 176 B) |
| QSPI_FLASH | 2 300 284 B | 2 301 612 B | +1 328 B | 2 311 876 B | +11 592 B |

Where the costs come from:
- **Release ITC +32 B:** the calls to `twPerfCount()` from `AudioStream::allocate` and `VoiceStreamManager::getSample`. Both live in ITC; the counter function itself is in flash.
- **Profiling ITC +376 B over release:** the per-engine timing in `PolySynth::update`, which lives in ITC. It is acceptable for a developer build, but it is one more reason that build is never released.
- **External RAM:** the profiling build's 10 080 B comes out of the 39 448 B the linker had left over. `SAMPLE_MEMORY_SIZE` is unchanged.
- **MK66:** the profiling build keeps the windows in normal RAM (+10 080 B, 64.9 % used); the release build adds +32 B.

### 1b. Review 03 builds

| Build | Commit | CI run | ITC | DTC | OC | SDRAM | Flash |
|---|---|---|---|---|---|---|---|
| Instrumentation (release flags) | `4e24c62` | 46897859992 | 127 688 B | 352 572 B (**0 B** over baseline) | 27 244 B | 67 069 416 B | 2 301 612 B |
| P6 runner (release flags) | `2eac23b` | 46897865309 | 127 688 B | 352 572 B (0 B) | 27 244 B | same | 2 301 628 B |
| P6 runner (profiling, owner artifact) | `f7ada60` | 46899419834 | 128 104 B (+416 B) | 352 628 B (+56 B) | 27 244 B | 67 081 608 B (+12 192 B) | 2 321 596 B |

The release-flag P6 build matches the instrumentation build in every fast-RAM region, because the runner is compiled only with `TWISTED_PERF`. In the profiling build, the runner's tables and buffers sit in external RAM (TWP-032). Its DTC cost is 56 B of state.

### 1c. Review 04 builds (Tracker+)

| Build | Commit | CI run | ITC | DTC | OC | SDRAM | Flash |
|---|---|---|---|---|---|---|---|
| Baseline | `23f2099` | 46883874614 | 127 656 B | 352 572 B | 27 212 B | 67 069 416 B | 2 300 284 B |
| P6, release flags | `ddd4ba9` | 47011555609 | 127 688 B (+32) | 352 572 B (**+0**) | 27 244 B (+32) | same | 2 301 628 B |
| P6, profiling (**owner package**) | `a89491c` | 47012657899 | 128 104 B (+448) | 352 636 B (+64) | 27 244 B (+32) | 67 091 144 B (+21 728) | 2 329 628 B |
| P1 candidates, release flags | `bcc4c28` | 47012598574 | 127 688 B (+32) | 352 572 B (**+0**) | 27 244 B (+32) | same | 2 301 876 B |

- Free ITC: 3 408 B at baseline, 3 376 B in release-flag builds, 2 960 B in the profiling build.
- DTC stack margin: 7 876 B at baseline and in every release-flag build; 7 812 B in the profiling build.
- The P1 candidates cost +264 B of flash against the instrumentation build and nothing in any fast RAM region. The JUNO and REESE render code is in flash, as before.
- The profiling build's SDRAM use (windows, report slots, runner tables and buffers) comes from the linker's unused 39 KB. `SAMPLE_MEMORY_SIZE` is unchanged.

### 1d. Review 05 builds (Tracker+)

| Build | Commit | CI run | ITC | DTC | OC | SDRAM | Flash |
|---|---|---|---|---|---|---|---|
| Baseline | `23f2099` | 46883874614 | 127 656 B | 352 572 B | 27 212 B | 67 069 416 B | 2 300 284 B |
| P6, release flags | `edea604` | 47082462533 | 127 688 B (+32) | 352 572 B (**+0**) | 27 244 B (+32) | same | 2 301 628 B |
| P6, profiling (**owner package**) | `edea604` | 47082449547 | 128 112 B (+456) | 352 580 B (+8) | 27 244 B (+32) | 67 094 792 B (+25 376) | 2 331 292 B |
| P1 candidates, release flags | `28c1b12` | 47081452990 | 127 688 B (+32) | 352 572 B (**+0**) | 27 244 B | same | 2 301 892 B |
| P3 candidate, release flags | `86ed54f` | 47081636322 | 127 688 B | 352 572 B (**+0**) | 27 244 B | same | 2 301 572 B |
| P4 as built | `a280afc` | 47081743172 | 127 688 B | 352 572 B | 27 244 B | same | 2 301 612 B |
| P4 `-O3` on four engine files | `a280afc` | 47081758489 | 127 688 B | 352 572 B | 27 244 B | same | 2 309 228 B |
| P2, profiling | `9f043d2` | 47082487435 | — | 352 580 B | — | — | — |
| P5, profiling | `2233966` | 47082502115 | — | 352 580 B | — | — | — |

- **No release-flag build uses a byte more DTC than the baseline.** The stack margin is 7 876 B in all of them, and 7 868 B in the profiling build.
- The profiling build's DTC cost fell from +64 B to +8 B: the runner's state moved to external RAM with the rest of its data.
- Free ITC: 3 376 B in release-flag builds, 2 952 B in the profiling build.
- Original Tracker (MK66), profiling build: flash 967 880 B (92.30 %), RAM 185 572 B.
- FlexRAM split, heap size, stack size and `SAMPLE_MEMORY_SIZE` are unchanged on every branch.
- Heap minimum and stack high-water are still unmeasured: they come from the hardware run.

### 1e. IR-013 builds (Tracker+)

| Build | Commit | CI run | ITC | DTC | OC | External RAM `.bss` | External RAM total | Flash |
|---|---|---|---|---|---|---|---|---|
| v1.20.1 source, audited | `b63c733` | 48139436832 | 127 656 B | 352 572 B | 27 212 B | **0 B** | 67 069 416 B | 2 300 284 B |
| Failed build, audited | `8d9dfe9` (= `edea604` source) | 48139465290 | 128 112 B | 352 580 B | 27 244 B | **25 348 B** | 67 094 792 B | 2 331 292 B |
| A: release flags + boot trace | `15ec684` | 48139706502 | 127 688 B | 352 572 B (+0) | 27 244 B | 0 B | 67 069 416 B | 2 301 828 B |
| B: profiler, no runner | `15ec684` | 48139723673 | 128 112 B | 352 580 B (+8) | 27 248 B | 0 B | 67 081 608 B | 2 314 612 B |
| C: profiler + runner | `15ec684` | 48139741327 | 128 112 B | 352 580 B (+8) | 27 252 B | 0 B | 67 094 760 B | 2 331 564 B |

- The correction costs 4 B (B) and 8 B (C) of OC RAM for two "cleared" flags, and nothing in DTC or ITC.
- **Rule (IR-013):** nothing may be placed in external RAM `.bss` or `.data`, and no object in external RAM may have a constructor. The reset handler writes those before the SDRAM controller is set up. Enforced by the linker and by CI.
- The memory map, heap, stack and `SAMPLE_MEMORY_SIZE` are unchanged.

### 1f. Review 06 builds (Tracker+)

| Build | Commit | CI run | ITC | DTC | OC | External RAM `.bss` | Flash |
|---|---|---|---|---|---|---|---|
| v1.20.1 | `1dff845` | (baseline) | 127 656 B | 352 572 B | 27 212 B | 0 B | 2 300 284 B |
| A: release flags + boot trace | `7d78123` | 48153175688 | 127 688 B | 352 572 B (**+0**) | 27 244 B | 0 B | 2 302 060 B |
| B: profiler, no runner | `7d78123` | 48153186609 | 128 112 B | 352 580 B (+8) | 27 248 B | 0 B | 2 314 876 B |
| C: profiler + runner | `7d78123` | 48153199426 | 128 112 B | 352 580 B (+8) | 27 252 B | 0 B | 2 331 828 B |
| P1 with the start-up rules | `4e6d42e` | 48153212062 | 127 688 B | 352 572 B (+0) | 27 244 B | 0 B | 2 302 028 B |
| P3 with the start-up rules | `7e66664` | 48153225240 | 127 688 B | 352 572 B (+0) | 27 244 B | 0 B | 2 301 708 B |
| P4 with the start-up rules | `a315f40` | 48153236118 | 127 688 B | 352 572 B (+0) | 27 244 B | 0 B | 2 301 748 B |

- The review 06 changes to the boot trace cost 232 B of flash in Build A and nothing in any RAM region.
- FlexRAM split, heap, stack and `SAMPLE_MEMORY_SIZE` are unchanged on every branch.

### 1g. Review 07 builds (Tracker+)

| Build | Commit | CI run | ITC | DTC | OC | External RAM | Flash |
|---|---|---|---|---|---|---|---|
| P1 before the CRAFTY candidates | `4e6d42e` | 48153212062 | 127 688 B | 352 572 B | 27 244 B | 67 069 416 B | 2 302 028 B |
| P1 with the CRAFTY candidates (TWP-061) | `fbc0960` | 48169008056 | 127 584 B (−104) | 352 572 B (+0) | 27 244 B | 67 069 480 B (+64) | 2 302 044 B (+16) |
| Fix branch, Build B configuration (verified write, TWP-063) | `ebafd6e` | 48169083607 | 128 112 B | 352 580 B | 27 248 B | — | 2 314 924 B (+48) |
| P4 with the `lroundf` test | `9c8a24e` | 48169054273 | 127 688 B | 352 572 B | 27 244 B | — | 2 301 748 B |

- The CRAFTY candidate adds four floats to each CRAFTY filter: +64 B of external RAM in the CRAFTY pool. `SAMPLE_MEMORY_SIZE` is unchanged. Free external RAM in a release-flag build: 39 448 B before, 39 384 B after.
- FlexRAM split, heap and stack are unchanged on every branch.

## 2. Tracker Mini (IMX)

| Region | Baseline used | `27e1349` release | `74098ae` release | Δ (`74098ae`) | `74098ae` profiling |
|---|---|---|---|---|---|
| SRAM_ITC | 127 640 B | 127 664 B | 127 672 B | +32 B | 128 048 B |
| SRAM_DTC | 352 908 B | 352 932 B | 352 908 B | 0 B | 352 908 B |
| SRAM_OC | 27 212 B | 27 212 B | 27 244 B | +32 B | 27 244 B |
| EXTERNAL_RAM | 67 069 416 B | same | same | 0 | 67 079 496 B |
| QSPI_FLASH | 2 043 748 B | 2 044 852 B | 2 045 076 B | +1 328 B | 2 055 340 B |

## 3. Original Tracker (MK66)

| Region | Size | Baseline used | `74098ae` release | Δ | `74098ae` profiling |
|---|---|---|---|---|---|
| FLASH | 1 MB | 938 136 B (89.47 %) | 939 376 B | +1 240 B | 948 876 B (90.49 %) |
| RAM | 256 KB | 160 132 B | 160 164 B | +32 B | 170 244 B (64.94 %) |
| EXTERNAL_RAM | 16 MB | 15 609 240 B | same | 0 | same |

## 4. Rules for candidates

1. Every candidate states its cost per region before review. CI gives the exact figure.
2. **ITC (3.33 KiB free at baseline, 3.30 KiB with the release instrumentation)** is the scarcest region and a hard engineering constraint. Moving code into ITC must free at least as much elsewhere, or show a measured gain that justifies it.
3. **DTC (7.69 KiB linker margin)** is the stack's overflow slack (see §1). Stack safety is a mandatory requirement: this margin is **not** available for new data. Nothing may be added to DTC `.bss`/`.data` unless a measured stack high-water (B15, B16) shows the margin is not needed, and the owner and reviewer approve it. The release instrumentation adds 0 B to DTC.
4. **EXTERNAL_RAM** is effectively full: 39 KB free out of 64 MB. Twisted buffers have so far been carved out of `SAMPLE_MEMORY_SIZE`. Under the mandatory restrictions, no further cut to resident sample memory is allowed without workload testing and owner approval.
5. Large stack frames in main-loop file code: `cDisplay::readImgFromSd` 5 072 B, `ProjectSave::copyInstruments` 4 832 B, `saveSampleDataToWorkspace` 4 168 B (CI `TrackerPlus_stack_usage.txt`). The stack is 20 KB, and a nested chain of these could go past its base into the heap (TWP-018). `stack_high_water_bytes` from B15 and B16 decides whether action is needed.
