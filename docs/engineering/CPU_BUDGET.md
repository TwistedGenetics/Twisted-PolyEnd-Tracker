# CPU Budget

## 1. Deadline

| Platform | CPU clock | Sample rate | Block | Period | Period (cycles) |
|---|---|---|---|---|---|
| Tracker+ / Mini (IMX RT1051, Cortex-M7) | 600 MHz | 44100.0 Hz | 128 samples | 2902.5 µs | 1 741 497 |
| Original Tracker (MK66, Cortex-M4) | 180 MHz | 44117.647 Hz | 128 samples | 2901.3 µs | 522 240 |

The clock and the sample rate are fixed by the mandatory restrictions: no overclocking and no rate change.

## 2. Budget split (IMX, per block)

| Consumer | Budget | Basis | Measured |
|---|---|---|---|
| Audio callback (`updateAudioBuffers`) peak | ≤ 80 % of period (2322 µs) | Programme ceiling | not yet |
| Audio callback mean | baseline − 20 % (stretch −30 %) | Programme target | not yet |
| Rest of the audio interrupt (USB audio fill, input callback, entry/exit) | not measured (TWP-006) | — | not yet |
| Other interrupts (SysTick, USB, MIDI UART, SD DMA, display SPI) | remainder | — | not yet |
| Main loop | everything left | must keep UI responsive and SD streaming fed | not yet |

The 20 % left above the 80 % ceiling is for the parts the meter does not see (TWP-006), the other interrupts and the main loop. Phase 2 measures how much of it they really use.

## 3. Measurement points

| Point | Where | Build |
|---|---|---|
| Audio callback time, interval, overruns, ceiling breaches | `Profiler::start/stopMeasuringAudio` in `TrackerImpl::updateAudioBuffers` | all |
| Percentiles (0.5 % bins up to 200 %) | `Profiler` histogram | `TWISTED_PERF` |
| Audio interrupt held off | `enable/disableAudioInterrupt` (IMX) | `TWISTED_PERF` |
| Main-loop parts (SD stream, display, backlight, exporter, slice detector, file manager, interface, sequencer, whole update, loop period) | `TrackerImpl::update` | `TWISTED_PERF` |
| Measuring cost | `Profiler::calibrate()`: real start/stop on a separate instance. Reported as `profiler_cost_cycles` (min/mean: meter = release path, meter+window, +handoff, +reset, engine record) | `TWISTED_PERF` |
| Per-engine render time | `PolySynth::update` around each part's render, by engine type | `TWISTED_PERF` |

The profiler's own cost on the hardware has **not** been measured yet. HARDWARE_TEST_PLAN.md step 3 measures it in two ways:
- the calibration line from a real unit
- the meter readings of the baseline, release and profiling builds on the same project

## 4. Baseline values

None yet. Phase 2 fills this table from B01–B16 at `1dff845`, using `perf/phase0-1` profiling builds. The release build's profiler fixes do not change audio work, so they do not affect the baseline. The developer build adds the histogram update, and the report states that cost.

| Benchmark | Mean % | p99 % | p99.9 % | Max % | Overruns | Commit |
|---|---|---|---|---|---|---|
| B01–B16 | — | — | — | — | — | — |

## 5. Per-engine budget (review 02)

Budgets are **proposed targets, not measurements**. Units: share of one block period (2 902.5 µs on IMX), as printed in the `engines:` lines of the profiling build, with **8 voices of one part playing a 4-note chord every 4th step** (PE projects, E01–E12).

The audio budget is split as follows (peak ≤ 80 %):
- synth parts: 3 parts × up to 15 % = 45 %
- sample playback and its effects: 25 %
- master effects and mixing: 10 %

The 20 % above the ceiling stays for the parts of the interrupt the meter does not see, and for the main loop (§2).

| Engine (`InstrumentTypeId`) | Source | Mean budget | p99 budget | Measured mean | Measured p99 | Status |
|---|---|---|---|---|---|---|
| Simple analog | prebuilt `libPolyDSP` | ≤ 10 % | ≤ 12 % | — | — | Measure only (cannot be changed) |
| Fat analog | prebuilt | ≤ 15 % | ≤ 18 % | — | — | Measure only |
| VA | prebuilt | ≤ 15 % | ≤ 18 % | — | — | Measure only |
| FM (stock) | prebuilt | ≤ 12 % | ≤ 15 % | — | — | Measure only |
| Drum | prebuilt | ≤ 10 % | ≤ 12 % | — | — | Measure only |
| Shaping | prebuilt | ≤ 12 % | ≤ 15 % | — | — | Measure only |
| Chiptune | `core/synth/engines` | ≤ 10 % | ≤ 12 % | — | — | P1 |
| REESE | `core/synth/engines` | ≤ 15 % | ≤ 18 % | — | — | P1 (H-04) |
| CRAFTY | `core/synth/crafty` | ≤ 15 % | ≤ 20 % | — | — | P1. Earlier gains unverified (TWP-015) |
| SUB | `core/synth/engines` | ≤ 12 % | ≤ 15 % | — | — | P1 (H-04) |
| JUNO | `core/synth/engines` | ≤ 15 % | ≤ 18 % | — | — | P1 (H-01) |
| DX7 | `core/synth/engines` | ≤ 15 % | ≤ 18 % | — | — | P1 |

The wavetable engine type exists in `InstrumentTypeId`, but it is not in `Synth::kSynthTypes`, so users cannot select it, and it is left out (TWP-034).

Any engine whose measurement exceeds its budget becomes a P1 candidate. The **programme target stays 20 % relative reduction (30 % stretch) of total audio-callback CPU on the B-suite**. The per-engine budgets show where that reduction has to come from.

## 6. Review 05 update

**No engine has been measured yet.** Every "Measured" cell above is still empty, and stays empty until the owner's hardware run. Nothing below is a speed result.

What is known without hardware:

| Engine | Candidate | Output | Static change |
|---|---|---|---|
| JUNO | Chorus phase without per-sample software double (TWP-030) | Bit-exact in renders; rounding-tie note TWP-046 | Compare, subtract, add and convert calls gone from the sample loop |
| REESE | Distortion constants once per 32-sample tick (TWP-041) | Bit-exact | `pow` and a division leave the sample loop |
| SUB | Fold without `fmod` on the common path (TWP-047) | Bit-exact | One library call per sample avoided in fold mode |
| CRAFTY | None yet (TWP-051 needs a decision) | — | — |
| Sample playback | Glide time in whole numbers (TWP-048) | Exact | Per note only; small |

Compiler experiment (P4, TWP-049), Tracker+, render function sizes in bytes:

| Function | As built | `-O3` on that file |
|---|---|---|
| REESE `renderVoiceAudio` | 6 104 | 8 136 |
| Chiptune `renderVoiceAudio` | 5 896 | 6 046 |
| SUB `renderVoiceAudio` | 5 228 | 5 208 |
| JUNO `renderVoiceAudio` | 3 916 | 3 990 |
| All engine functions | 166 538 | 175 014 |
| Flash image | 2 301 612 | 2 309 228 (+7 616) |

ITC, DTC and OC are the same in both builds. Whether `-O3` is faster is unknown.

New measuring point (P5): `sd_stream_gap`, the time between two services of the SD stream in the main loop.

The order of work after the first hardware run is unchanged: rank engines by measured share against these budgets, then time each candidate against the baseline, three runs each.

## 7. Review 06 update

Still no measurement: no build has run on hardware. New static evidence only:

- Compiler experiment TWP-060: `-fno-math-errno` on four engine files removes 364 `lroundf` call sites and merges 36 repeated `powf`/`expf` calls in the Tracker+ image. Equivalence on the target and speed are both unproven. Nothing adopted.
- Maths-library call sites in the whole Tracker+ image, as built: `lroundf` 402, `powf` 80, `expf` 64, `roundf` 21, `sinf` 14, `log10f` 12, `fabsf` 12, `pow` 7, `exp2f` 7, `cosf` 7, `logf` 5, `floorf` 5, `tanf` 4, `sqrtf` 2, `log2f` 2, `fmod` 2, `ceilf` 2, `fmodf` 1, `exp` 1. These are sites, not how often each runs.
