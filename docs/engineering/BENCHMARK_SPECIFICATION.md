# Benchmark Specification (B01–B16)

**Status:** working definitions written by the developer. If instruction 001 defines B01–B16 differently, its wording replaces this file.

## 1. Required output for every benchmark run

Every row in a results table must have all of the following. The developer profiling build (`*_PERF_<sha>.ptf`) writes the fields marked ✔ to `/TwistedPerf.txt`, one block per **measurement window**:
- A window opens and closes at play-start, at play-stop, and every 120 s while stopped. The header line names both edges, for example `stopped-120s -> play-start`.
- Each window is one coherent run. Its figures (stats, percentiles, engines, counters) come from the same blocks, and `audio_blocks` equals the histogram total.
- Reports are written only while stopped. A window that could not be kept appears as a count in `report_telemetry` (dropped, lost, merged boundaries, forced handoffs). Any non-zero value means a run is missing, and the set must be repeated.

| Field | Source | Auto |
|---|---|---|
| Mean audio CPU (% of block period) | `audio_cpu_mean_pct` | ✔ |
| p99 audio CPU | `audio_cpu_p99_pct` (0.5 % bins of each block's own deadline, upper edge reported, so up to 0.5 % high) | ✔ |
| p99.9 audio CPU | `audio_cpu_p99_9_pct`; prints `>200.0 (overflow bin)` when it falls above 200 %; `blocks_over_200_pct` gives the count | ✔ |
| Maximum callback time | `audio_cpu_max_pct`, `max_time_us` | ✔ |
| Deadline overruns | `deadline_overruns` (callback longer than the period), `over_80_pct_ceiling`, `late_callbacks` | ✔ |
| Allocation failures | `allocation_failures` (audio block pool) | ✔ |
| Streaming underruns | `streaming_underrun_samples`, `stream_sync_fills`, `sync_fallbacks` | ✔ |
| Memory | `heap_free_min_bytes`, `stack_high_water_bytes`, `audio_pool_blocks_max_since_boot`; static regions from the CI `*_sections.txt` | ✔ / CI |
| Firmware size | CI `hashes.txt` and `*_sections.txt` for the commit | CI |
| Duration | `duration_ms` (sum of audio intervals, and wall clock) | ✔ |
| Block length | `block_samples` range and `length_changes` | ✔ |
| Per-engine cost | `engines:` renders, mean µs, max µs, mean % of period | ✔ |
| Profiler cost | `profiler_cost_cycles` (min/mean: meter, meter+window, handoff, reset, engine record) | ✔ |
| Hardware revision | Written by the operator (unit serial or board revision, SD card model) | operator |
| Commit | `firmware: … build <sha>` line | ✔ |

## 2. Run rules

1. Flash the profiling build for the commit under test. Check the SHA-256 against the CI `hashes.txt`.
2. Use the same SD card, the same project files (kept in `/PerfBench/` on the card) and a cold boot before each set.
3. Each benchmark runs for its stated duration, from Play to Stop. Run it **3 times**. Report each run and the median.
4. Do not touch the unit during a run unless the benchmark says so. Keep the screen on the Pattern Editor unless stated.
5. A difference counts as real only if the medians differ by more than the spread of the three runs.
6. Copy `/TwistedPerf.txt` off the card after each set and name it `<commit>_<benchmark>.txt`.

## 3. Benchmarks

The benchmark projects are reproducible from:
- the deterministic sample set (`tools/perf/make_bench_samples.py`, checked against `tools/perf/bench/REFERENCE_MANIFEST.sha256`)
- the step-by-step recipes in BENCHMARK_PROJECTS.md

Once saved on the unit, each project folder is hashed and the hashes are recorded there. Until the owner has built them, the projects do not exist and no B-run can be made.

| ID | Name | Workload | Duration | What it checks |
|---|---|---|---|---|
| B01 | Idle | Project loaded, transport stopped, no input; use the first complete `stopped-120s` block | 2 min | Baseline cost of the audio path |
| B02 | Sample playback, light | 4 tracks, resident mono samples, no FX | 2 min | Sample engine floor |
| B03 | Sample playback, full | 8 tracks, resident stereo samples, every track triggering each step, per-track FX on | 3 min | Main sample-engine load |
| B04 | Master FX | B03 plus reverb, delay and master enhancer at typical settings | 3 min | FX chain cost |
| B05 | CRAFTY | 1 CRAFTY part, 8-voice chords every beat, filter and reverb on, user wavetables | 3 min | Heaviest synth engine |
| B06 | All synth engines | One part each of SUB, JUNO, DX7 and CRAFTY playing together | 3 min | Mixed synth load |
| B07 | Streaming, steady | 8 tracks streaming long stereo samples from SD | 5 min | SD streaming headroom, underruns |
| B08 | Streaming, stress | B07 with retriggers every step and slices jumping | 3 min | Worst-case streaming |
| B09 | MIDI heavy | External MIDI clock in, dense notes in on 4 channels, MIDI out on 4 tracks | 3 min | MIDI path in the audio callback |
| B10 | Patch change | During B05, change the CRAFTY preset 20 times (once every 5 s) | 2 min | Audio held off by `assignPatch` (TWP-010) |
| B11 | Random Patch | During B06, press Random Patch on each engine in turn every 5 s | 2 min | Same as B10, wider |
| B12 | UI navigation | During B03, move through every main screen and open the instrument list and file browser | 2 min | UI cost against audio deadlines |
| B13 | Capture | During B09, use Capture (Shift + Instr) 10 times | 2 min | Capture feature cost |
| B14 | Song mode | Song with Twisted sections, Loop Section jumps every 8 bars | 5 min | Sequencer and song-mode cost |
| B15 | Sample editor and load | While stopped: load a 60 s stereo sample, apply 3 `.ptfx` effects, save; use the `stopped-120s` block(s) covering the work. A window that ends during a load is extended until the file manager is idle | ≈ 2 min | Long operations; heap low point |
| B16 | Soak | B06 and B07 combined, looping | 60 min | Long-run drift, heap minimum, freezes (TWP-013) |

## 4. Pass criteria (targets, not results)

- Ceiling: `audio_cpu_max_pct` below 80 on every benchmark, with `deadline_overruns = 0`, `allocation_failures = 0` and `streaming_underrun_samples = 0` on B01–B14.
- Improvement: median mean and median p99 at least 20 % lower than the baseline commit (stretch 30 %), with no other field worse.

## 5. Engine suite (E01–E12)

Every user-selectable synth engine (`Synth::kSynthTypes`) is in the suite. The wavetable type exists in `InstrumentTypeId` but is not selectable, so it is not included (TWP-034). MIDI out renders no audio, so it is not included either.

The diagnostic firmware builds each `PEnn` project itself (P6). Each has:
- synth part 1 set to the engine's **Init** patch, 8 voices
- tracks 1–4 playing C, E, G, B on every 4th step at 170 BPM

| ID | Engine (`engines:` name) | `kSynthTypes` index | Source |
|---|---|---|---|
| E01 | Simple analog (`simple_analog`) | 0 | prebuilt |
| E02 | Fat analog (`fat_analog`) | 1 | prebuilt |
| E03 | VA (`va`) | 2 | prebuilt |
| E04 | FM, stock (`fm_stock`) | 3 | prebuilt |
| E05 | Drum (`drum`) | 4 | prebuilt |
| E06 | Shaping (`shaping`) | 5 | prebuilt |
| E07 | Chiptune (`chiptune`) | 6 | core |
| E08 | REESE (`reese`) | 7 | core |
| E09 | CRAFTY (`crafty`) | 8 | core |
| E10 | SUB (`sub`) | 9 | core |
| E11 | JUNO (`juno`) | 10 | core |
| E12 | DX7 (`dx7`) | 11 | core |

For each engine, record the `engines:` line plus the §1 fields. The per-engine budgets are in CPU_BUDGET.md §5. The same projects are used for the engine render comparison in DSP_VALIDATION.md §3.

## 6. Automation (P6)

The diagnostic firmware's benchmark runner (`core/source/TwistedBench.cpp`) runs the plan in `/PerfBench/RUN.txt`. It builds any missing projects, then for each line it opens the project, waits 4 s, labels the window (`B03 run 2/3 PB03`), plays for the set time and stops.

Benchmarks that need a person or outside equipment stay manual and optional:
- B09 (external MIDI)
- B10/B11 (patch changes)
- B12 (UI navigation)
- B13 (Capture)
- B14 (song mode)
- B15 (sample editing)
- B16 (60-minute soak; can be added to `RUN.txt` as `B06 1 3600`)

**L01** is the loopback run: a 1 kHz tone streamed from the card for the recording check (IR-012).
