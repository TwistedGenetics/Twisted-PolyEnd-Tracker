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
