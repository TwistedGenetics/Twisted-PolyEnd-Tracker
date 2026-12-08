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

## Status at review 05

All six workstreams have commits. Nothing is merged to `main`. Nothing has been measured on hardware.

| WS | Branch (head) | New since review 04 | Evidence | Next |
|---|---|---|---|---|
| P1 | `perf/p1-synth-engines` (`28c1b12`) | JUNO and REESE validation extended (long renders, extreme notes, automation, direct tick comparison). SUB candidate: fold without `fmod` on the common path (TWP-047). CRAFTY: read; one possible saving needs a behaviour decision (TWP-051). | CI 47081452990: JUNO 240.9 M, REESE 222.2 M, SUB 236.9 M samples bit-exact | E07, E08, E11 before and after on hardware; CRAFTY harness into CI |
| P2 | `perf/p2-memory` (`9f043d2`) | Scratch-buffer lifetime analysis finished by reading; runtime watch added to profiling builds (TWP-042). No memory-map change. | CI 47082487435; profiler test T21 | Hardware figures: scratch watch, heap and stack |
| P3 | `perf/p3-sample-playback` (`86ed54f`) | Glide time in whole numbers instead of double (TWP-048). Granular, wavetable and playback loops read: no further safe candidate without a render harness. | CI 47081636322: 0 of 65 536 inputs differ; flash −40 B | Render harness for `AudioPlayMemory` |
| P4 | `perf/p4-compiler-dsp` (`a280afc`) | Per-file option mechanism; engine function-size report; first `-O3` experiment (TWP-049) | CI 47081743172 and 47081758489: flash +7 616 B, ITC/DTC unchanged | Timing of both builds on hardware |
| P5 | `perf/p5-scheduling` (`2233966`) | SD stream service-gap timing (TWP-050). No scheduling change: none is justified without figures. | CI 47082502115; profiler test T20 | Hardware figures |
| P6 | `perf/p6-bench-automation` (`edea604`) | Runner logic separated and host-tested (TWP-044); smoke-only package (TWP-045); P2 and P5 instrumentation merged in | CI 47082449547 (**owner package**), 47082462533 (release flags) | Owner smoke test |

## Status after IR-013 (2026-12-08)

- **Hardware testing is suspended.** The first diagnostic firmware did not start (IR-013_STARTUP_FAILURE.md).
- **P6:** correction and stepwise builds on `fix/ir-013-startup` (`15ec684`), awaiting review.
- **P2, P5:** their profiling builds carry the same defect and must take the correction before any is used. Their release-flag code is unaffected.
- **P1, P3, P4:** unaffected by this defect; their heads are unchanged since review 05 (`28c1b12`, `86ed54f`, `a280afc`). No new candidate was added in this round: the round went to IR-013.
- No build from any branch has yet been started successfully on a Tracker.

## Status at review 06 (2026-12-08)

The corrected start-up rules (linker check, start-up gate, mandatory test gate) are now on **every** workstream branch. P2, P5 and P6 are contained in `fix/ir-013-startup` and were fast-forwarded to it; P1, P3 and P4 had it merged in.

| WS | Branch (head) | This round | Evidence | Not done |
|---|---|---|---|---|
| P1 | `perf/p1-synth-engines` (`4e6d42e`) | Start-up rules merged. DSP check corrected so that it can fail (TWP-057), and shown failing on purpose. JUNO, REESE, SUB still bit-exact. | CI 48153212062; deliberate failure 48147531864 | **No new candidate.** CRAFTY optimisation not started: its render harness is not yet in CI. |
| P2 | `perf/p2-memory` (`7d78123`) | Start-up defect removed from its profiling code | CI of the fix branch | Shared-buffer lifetimes still need the hardware figures |
| P3 | `perf/p3-sample-playback` (`7e66664`) | Start-up rules merged; playback test now mandatory | CI 48153225240 | **Granular playback, wavetable interpolation, sample engine: not started.** They need a render harness for `AudioPlayMemory` first. |
| P4 | `perf/p4-compiler-dsp` (`a315f40`) | Maths-call report; two new experiments (TWP-060) | CI 48147671264, 48147683363, 48147740063; merged head 48153236118 | Timing on hardware |
| P5 | `perf/p5-scheduling` (`7d78123`) | Start-up defect removed | CI of the fix branch | Audio graph processing: not started |
| P6 | `perf/p6-bench-automation` (`7d78123`) | Review 06 pre-flash checks; Build A package | REVIEW_06_PREFLIGHT.md | Hardware |

Plainly: this round went to the six pre-flash checks and to making the gates real. Of the seven parallel priorities review 06 listed, compiler experiments advanced; CRAFTY, granular playback, wavetable interpolation, audio graph and sample engine did not, and shared-buffer analysis is waiting for hardware. The next step for the DSP items is the two render harnesses (CRAFTY, `AudioPlayMemory`), so that candidates can be compared bit for bit as JUNO, REESE and SUB are.

## Status at review 07 (2026-12-08)

See REVIEW_07_STATUS.md §5 for the table of what was and was not done against each priority.

| WS | Branch (head) | This round |
|---|---|---|
| P1 | `perf/p1-synth-engines` (`fbc0960`) | CRAFTY candidates (TWP-061); CRAFTY in the DSP comparison; option experiment comparison |
| P2 | `perf/p2-memory` (`ebafd6e`) | Fast-forwarded; nothing new |
| P3 | `perf/p3-sample-playback` (`7e66664`) | Wavetable candidate identified (TWP-062); nothing implemented |
| P4 | `perf/p4-compiler-dsp` (`9c8a24e`) | `lroundf` validation for the `-fno-math-errno` experiment |
| P5 | `perf/p5-scheduling` (`ebafd6e`) | Fast-forwarded; nothing new |
| P6 | `perf/p6-bench-automation` (`ebafd6e`) | Verified write before releasing crash evidence (TWP-063); Build A package |

## Status at review 08 (2026-12-08)

P3 `perf/p3-sample-playback` is now at `88cceb8`: sample-player render harness, comparison as a mandatory test, wavetable candidate TWP-062. Other heads unchanged since review 07. Details: REVIEW_08_STATUS.md.
