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

### 1c. ITC check after the reverb optimisation (TASK.md, 9–10 Dec 2026)

The CRAFTY reverb's written-out loops (`3c12a61`) and the P1/P3 candidates took most of the ITC that was free at the baseline. Release builds, Tracker+:

| Build | Commit | ITC used | ITC free | DTC | OC | Source |
|---|---|---|---|---|---|---|
| Baseline v1.20.1 | `23f2099` | 127 656 B | 3 408 B | 352 572 B | 27 212 B | CI 46883874614 |
| Before this candidate (reverb optimisation included) | `2592fa6` | 129 152 B | 1 912 B | 352 564 B | 27 260 B | local build, same compiler release (xPack 10.3.1 20210824) |
| This candidate (OD-001, OD-002) | `6d190b0` | 129 896 B | **1 168 B** | 352 564 B local / 352 568 B CI (0 B change) | 27 268 B (+8 B) | CI 48433292235 and local |

- Tracker Mini release: ITC 129 880 B (1 184 B free). Profiling build with the benchmark runner (`PERF_6d190b0`, CI 48433304188): Tracker+ ITC 130 328 B, **736 B free**.
- Where the +744 B went: reverb, delay and limiter update functions +378 B, four flash veneers +32 B (OD-001); CRAFTY render +222 B and its reverb block function +116 B (OD-002). Bookkeeping that runs once a block (the delay's and limiters' idle checks, the reverb's tracked pass) was put in flash to keep ITC for per-sample loops.
- The engine object (`engine`, in DTC) is still 10 048 B: the new counters sit in padding or in OC.
- **ITC is now the binding limit.** Nothing more can move into ITC without moving something out. The options are unchanged from MEMORY_RECOVERY.md: A (a FlexRAM bank from DTC to ITC: +32 KiB, paid for by the heap; needs the measured heap minimum and owner approval) and C (`Sequencer::play_microStep`, about 6 KB, to flash: an I-cache refill once a micro-step, to be measured). Neither is in this candidate.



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
