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
