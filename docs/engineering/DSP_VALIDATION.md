# DSP Validation

## 1. Purpose

Any change that touches audio code must show that the sound is unchanged, or that it changes only in a way the owner has approved. Speed gained by lowering quality is not allowed (mandatory restrictions: no rate, interpolation or bit-depth reduction, and no global unsafe float flags).

## 2. Phase 1 changes and their audio effect

| Change | Audio path touched? | Evidence |
|---|---|---|
| Profiler rewrite | No. It only reads the cycle counter before and after the audio work. | Code review: no audio buffer is read or written |
| Failure counters (`AudioStream::allocate`, `getSample` miss, sync fill/fallback) | Only on failure branches: one counter increment, values returned unchanged | Diff of `e7d97f5` |
| Audio IRQ-off timing (profiling builds) | No. It reads the cycle counter around the existing NVIC calls | Diff |
| Main-loop timing (profiling builds) | No | Diff |
| Review 01 corrections (`74098ae`): windows, atomic counters, per-engine timing | No sample values touched. Timing code runs around `renderAudioBuffer` (profiling builds only) | Diff |

The code does not touch the audio data. Review 01 (additional requirement 8) still requires a **targeted audio smoke test** for instrumentation changes, because extra cycles in the audio interrupt can change behaviour on the hardware. This is HARDWARE_TEST_PLAN.md step 2:
- a listening check of PB03, PB05 and PB07 on the baseline, the release instrumentation and the profiling build
- export comparison: bit-identical if the baseline's own exports repeat exactly

| Build | Smoke test | Export PB03 | Export PB05 | By | Date |
|---|---|---|---|---|---|
| A `1dff845` (v1.20.1) | — | — | — | owner | — |
| B `74098ae` release | — | — | — | owner | — |
| C `74098ae` profiling | — | — | — | owner | — |

Phase 3 candidates also need the full method below.

## 2a. Real-time audio integrity (review 02, IR-012)

Offline export runs in render mode, with no deadline, so it cannot show real-time behaviour. Real-time evidence for every build that goes on a unit:

| Check | How | Pass |
|---|---|---|
| Deadline counters | `TwistedPerf.txt`, every run | `deadline_overruns = 0`, `late_callbacks = 0`, `streaming_underrun_samples = 0`, `allocation_failures = 0` |
| Loopback / capture | PL01 plays a streamed 1 kHz sine; the owner records the main output; `tools/perf/analyze_loopback.py` | 0 events (a gap, repeat or click shows up as a sine-predictor spike; clock drift is allowed for) |
| Listening | Owner, headphones, B05/B06/B07 | No click, gap or stuck note noted |
| Export comparison (optional) | As before | Bit-identical if the baseline's own exports repeat exactly |

Analyser self-test (run in CI):
- a clean tone gives 0 events
- a 2.9 ms gap gives 1 event
- a 128-sample repeat gives 1 event

On the real `S_SINE_1K.wav` it passes. With one 128-frame block zeroed at 10 s, it reports one event at 10.000 s.

## 2b. Deterministic DSP comparisons (review 03)

Tooling, on `perf/p1-synth-engines` (`tools/perf/dsp/`):
- `render_engine.cpp` builds one voice from the firmware's own engine source on the build machine and renders it to a raw file. So far it is built for JUNO and REESE. The other Twisted engines (SUB, Chiptune, DX7, CRAFTY) use the same voice interface but have not been built with it yet. The stock engines are prebuilt ARM libraries and cannot be rendered this way.
- `compare_engine.py` renders a matrix of presets, settings, notes (C1, C4, C7) and velocities (1, 64, 127) with the baseline and the candidate build, and compares every sample.
- `run_dsp_checks.sh` takes the baseline sources from commit `0129fc1`, builds both, and runs the comparison. CI runs it with the build reports (`dsp_equivalence.txt`).

Results (CI run 47012598574, candidate `bcc4c28`, baseline `0129fc1`):

| Candidate | Cases | Samples compared | Samples that differ | Verdict |
|---|---|---|---|---|
| JUNO chorus phase (TWP-030) | 614 | 68 011 520 | 0 | Bit-exact |
| REESE distortion constants (TWP-041) | 1 170 | 119 808 000 | 0 | Bit-exact |
| `phaseToFloat` against an 80-bit reference | 41 310 723 values | — | 0 | Exact rounding |

Limits:
- The comparison runs on x86 with strict IEEE arithmetic and no fused multiply-add. It shows the two versions compute the same values; the ARM compiler may contract multiply-adds in both.
- It says nothing about speed.
- The comparison was checked for sensitivity: a deliberately wrong `phaseToFloat` (truncating) differs in 15.1 M samples.

Before a candidate is accepted it also needs the real-time checks of §2a on hardware and owner listening.

### Review 04 validation (CI run 47081452990, candidate `28c1b12`, baseline `0129fc1`)

The harness now also builds SUB, and can change parameters while a note plays (`auto=` : parameter, range, interval in samples, seed).

| Candidate | Cases | Samples compared | Samples that differ | Verdict |
|---|---|---|---|---|
| JUNO chorus phase (TWP-030) | 637 | 240 935 936 | 0 | Bit-exact |
| REESE distortion constants (TWP-041) | 1 194 | 222 197 504 | 0 | Bit-exact |
| SUB fold (TWP-047) | 1 541 | 236 870 400 | 0 | Bit-exact |

What review 04 asked to be tested:

| Asked for | Test | Result |
|---|---|---|
| JUNO fixed-point phase conversion | `phaseToFloat` against an 80-bit reference, 41.3 M values | 0 mismatches |
| JUNO wraparound | Old and new chorus tick side by side, 3.9 M ticks at all three chorus rates | 0 of 126 M phase values differ for arbitrary start times |
| JUNO rounding boundaries | Same, with start times built to land on rounding ties after a wrap | **72 083 of 18 M differ by one unit in the last place** (at most 2.3 × 10⁻¹⁰ of a cycle). See TWP-046 |
| JUNO extended note durations | Three 10-minute renders | Bit-exact |
| JUNO chorus modulation extremes | Chorus off, I, II, I+II; mode changed while playing; notes 0 and 127 | Bit-exact |
| REESE all distortion modes | Every type × amounts 0 to maximum × presets | Bit-exact |
| REESE continuous parameter changes and automation | Type and amount changed every block and at other rates; amount through zero; a 10-minute render | Bit-exact |
| REESE parameter update timing | Reasoning in TWP-041, plus the automation renders | No observable change found |
| SUB | Drive, drive type, crush and preset automated; direct comparison of the old and new fold expression for 60 M values | Bit-exact; 0 differ |
| Glide time (P3, TWP-048) | All 65 536 inputs, CI run 47081636322 | 0 differ |

Does moving the REESE calculation out of the sample loop change the modulation? On the evidence, no: a setting cannot change inside a 32-sample tick (TWP-041), and changing it at every tick boundary gives identical output. The one assumption is stated there.

Honest limits of this round:
- The JUNO tie difference above is real, and far below anything in the output; the renders do not show it.
- The SUB renders never reach the slow path of the fold, so the direct expression test is what covers it.
- CRAFTY renders on the developer's machine but is not yet in CI, and has no candidate.
- Heritage DSP character: the output is the same numbers, so the character is unchanged by these candidates. Listening on hardware is still required before acceptance.

## 2c. Sample-player render harness (review 08)

On `perf/p3-sample-playback` (`tools/perf/dsp/`):

- `render_sample.cpp` builds the firmware's own `AudioPlayMemory` (all ten `play_memory*.cpp` files) and its amplitude envelope (`effect_envelope.cpp`) on the build machine and renders one voice to 16-bit samples.
- `compare_sample.py` renders every case with a baseline build (`0129fc1`) and the candidate build and compares every sample. `run_sample_checks.sh` builds both. It is a mandatory CI test on that branch and takes under a minute.

What is real and what is stood in for:

| Part | In the harness |
|---|---|
| Sample player, all play modes; amplitude envelope | The firmware's source, unchanged |
| ARM-only helper instructions (`dspinst.h`) | The audio library's own C versions (its `KINETISL` branch), plus `SHADD16` written out |
| Audio block pool, "transmit" | Stood in for (a pool of 8 blocks; the output is captured) |
| Project structure, sample data | A deterministic 3-second test sample per channel (tones, a sweep, noise) |
| SD streaming manager | Stood in for: **resident samples only; streamed voices are not covered** |
| Filter, amplifier, effects after the player | Not in the harness |

Coverage asked for by review 08:

| Asked for | Cases |
|---|---|
| Forward and reverse playback | single shot, forward, backward and ping-pong loops (80 cases) |
| Loop boundaries | very short loop, loop at the very end, short sample, narrowed range (68) |
| Mono and stereo | left and right channel players, each with its own data |
| Slice and beat-slice playback | 2, 8 and 48 slices; first, middle, last; play-through on and off; three tempos (81) |
| Wavetable interpolation | seven window sizes, positions, interpolation on and off, moving window, moving tune (231, plus 4 at the pitch extremes) |
| Granular envelope processing | four grain lengths × three shapes × three loop types; both ends of the position range (112) |
| Granular pitch and modulation | position, grain length and tune moved while playing, all loop types and shapes (18) |
| Glide | a second note while the first is held; 0, 30, 300 and 3 000 ms; four play modes (32) |
| Extreme pitch and modulation | notes 0, 1, 118, 119; tune ±24; fine ±100 |
| Envelopes; long renders | four envelope shapes; three 60-second renders |

Total: 687 cases, 62 258 688 samples. Result for the P3 branch (glide change TWP-048 and wavetable change TWP-062) against the baseline: **0 samples differ** (local run; CI run in REVIEW_08_STATUS.md).

Sensitivity: five deliberate faults (glide factor, wavetable wrap, wavetable glide counter, granular envelope index, amplitude envelope ramp) were each detected, by 170 244 to 23.8 M differing samples.

Limits: the host compiles the firmware source with a different compiler and the library's C versions of the ARM helpers, so it shows that baseline and candidate compute the same thing, not what the Tracker's build does instruction by instruction. Streamed samples, the Akaizer mode and everything after the player are outside it.

## 3. Method for Phase 3 candidates

1. **Offline render comparison.**
   - Render each benchmark project with Export (render mode) on the baseline and on the candidate, with the same project, same seed and same SD card.
   - Compare the WAV files sample by sample.
   - Bit-exact output passes.
   - Otherwise report the peak absolute difference, RMS difference (dBFS) and the frequency of the largest error. The reviewer decides whether a non-bit-exact result is acceptable; the default is reject.
2. **Floating-point changes.**
   - Flags such as `-ffast-math` must not be set globally.
   - A per-file or per-function flag needs a stated reason and the render comparison above.
   - Denormal handling changes need a silence-tail test (a 30 s fade to silence must show no CPU spike and no change in output).
3. **Engine-specific checks.**
   - Synth engines: every engine in the engine suite (BENCHMARK_SPECIFICATION §5, E01–E13). That includes the stock engines and REESE, CRAFTY, SUB, JUNO and DX7. Each is checked with a note at C1, C4 and C7, at velocity 1, 64 and 127, using its preset 1 and the PE project, and compared as in step 1.
   - Sample engine: one-shot, loop, ping-pong, slice and wavetable modes, at pitch −24, 0 and +24.
4. **Listening check.** The owner listens to B03, B05 and B06 on the candidate. The owner gets the final say.

## 4. Records

One row per candidate:

| Candidate | Commit | Test | Bit-exact | Peak diff | RMS diff | Reviewer | Owner |
|---|---|---|---|---|---|---|---|
| — | — | — | — | — | — | — | — |
