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

## Status at review 03

| WS | Status | Initial findings (HOTSPOTS.md, MEMORY_RECOVERY.md) | Next step |
|---|---|---|---|
| P1 | Investigation | JUNO chorus phase in software double precision per sample (H-01). SUB, REESE and JUNO make 38, 33 and 16 float-libm calls in their render functions (H-04). The stock engines are a prebuilt proprietary library, `libPolyDSP.a`, so they can be measured but not changed (H-06). | Per-engine numbers from E01–E12; prototype H-01 with a bit-exactness check |
| P2 | Investigation | FlexRAM is set by the firmware's own `ResetISR` (GPR17), not the bootloader: 128 KB ITC / 352 KB DTC / 32 KB OC. Moving one 32 KB bank is the only route to the ITC/DTC targets. The SDRAM target (8–16 MiB) cannot be reached without sample memory: everything else totals 5.40 MiB. | Heap/stack low points from B15/B16, then a bank proposal for owner approval |
| P3 | Investigation | Envelope set-up in `AudioPlayMemory` uses software double (`f2d`/`dmul`/`d2uiz`), but per note, not per sample (H-03). The playback loops are already in ITC. | Measure B02–B08; look at the per-sample loops |
| P4 | Investigation | CMSIS-DSP is linked as the Cortex-M4 build (`libarm_cortexM4lf_math.a`) but only `arm_sin_q15` is used (2 call sites). An M7 build would bring nearly nothing (H-07). Core builds at `-O2` (H-08). | Per-file `-O3` / unrolling experiment on the hot files; size and ITC cost |
| P5 | Investigation | `engine.updateSdStream()` runs 3 times per main loop; the profiling build times every part of the loop | Main-loop figures from the hardware session |
| P6 | Delivered for review | Builder/runner, package, analysis tools (this submission) | Hardware session 1 |
