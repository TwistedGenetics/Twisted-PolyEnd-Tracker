# Parallel Workstreams (P1–P6)

Authorised by independent review 02. Each workstream has its own branch, cut from `perf/phase0-1` (the instrumentation baseline).
- Investigations may go ahead without hardware data.
- **An optimisation is accepted only on valid comparative measurements**: the same benchmark, the same hardware, baseline against candidate, at least 3 runs each (BENCHMARK_SPECIFICATION.md).
- Nothing reaches `main`.

| WS | Branch | Scope |
|---|---|---|
| P1 | `perf/p1-synth-engines` | CRAFTY, REESE, SUB, JUNO, DX7, Chiptune and the stock engines: profiling and optimisation |
| P2 | `perf/p2-memory` | Fast-RAM recovery (ITC/DTC), cold-code relocation, stack safety, SDRAM |
| P3 | `perf/p3-sample-playback` | Sample playback, granular, wavetable, Akaizer, voice streaming |
| P4 | `perf/p4-compiler-dsp` | Compiler options per file, Cortex-M7 CMSIS-DSP |
| P5 | `perf/p5-scheduling` | Display, sequencer and SD streaming scheduling in the main loop |
| P6 | `perf/p6-bench-automation` | On-device benchmark builder/runner, hardware test package, log analysis |

## Dependencies

```
P6 (benchmarks, package) ──► hardware session 1 ──► baseline numbers ──► acceptance of P1–P5 candidates
P2 (memory map) ──► P1/P3 moves of hot code into ITC (need free ITC first)
P4 (per-file flags) ──► P1/P3 (same files; P4 results decide whether hand changes are needed)
P5 independent; shares the main-loop timings from the profiling build
```

- **P1 and P3** can make and validate candidates now. Their comparisons need the hardware session.
- **P2:** any change to the memory map (FlexRAM banks, heap size) needs the heap and stack low points from the hardware session first (MEMORY_RECOVERY.md), plus owner approval.
- **P4:** flag experiments must keep the restrictions: no global unsafe floating-point flags, no audio-quality change.

## Status at review 04

| WS | Branch (head) | Progress | Evidence | Next |
|---|---|---|---|---|
| P1 | `perf/p1-synth-engines` (`bcc4c28`) | Two isolated candidates: JUNO chorus phase without per-sample double maths (TWP-030); REESE distortion constants once per block (TWP-041). Host render harness (built for JUNO and REESE so far). | CI 47012598574: builds for all products; JUNO 68.0 M and REESE 119.8 M samples bit-exact against the baseline | SUB and CRAFTY candidates with the same harness; hardware E08/E11 before and after |
| P2 | `perf/p2-memory` (`0129fc1`) | Scratch-buffer lifetime table started (MEMORY_RECOVERY §6); dynamic SDRAM notes (§7). No memory-map change. | Code reading | Finish the lifetime table; heap and stack figures from the hardware run |
| P3 | `perf/p3-sample-playback` (`0129fc1`) | Located the double-precision millisecond conversions (`play_memory.cpp:570, 1271, 1291`: `× 44.1` as a double) and the envelope helpers; they run per note or parameter change. Wavetable and granular loops not yet analysed. | CI scan | A render harness for `AudioPlayMemory`, like the engine one, before any candidate |
| P4 | `perf/p4-compiler-dsp` (`0129fc1`) | Plan only: per-file `-O3` on the Twisted engine files, with size and ITC cost recorded | — | First experiment build |
| P5 | `perf/p5-scheduling` (`0129fc1`) | Plan only: waits for the main-loop timings | — | Hardware figures |
| P6 | `perf/p6-bench-automation` (`a89491c`) | Review 03 safety checks implemented; smoke test; package rebuilt | CI 47012657899 (package), 47011555609 (release flags) | Owner smoke test |

Each candidate is isolated on its own branch and is accepted only on a hardware comparison against the baseline.

