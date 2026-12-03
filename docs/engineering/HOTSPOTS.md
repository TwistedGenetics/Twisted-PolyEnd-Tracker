# Initial Hotspot Investigation (read-only)

**Source:**
- CI static scan `TrackerPlus_memory_hotspots.txt`, from `tools/perf/memory_hotspot_scan.py` run on the Tracker+ image at `2eac23b`. It reads the disassembly and lists audio-path functions that call software double-precision helpers (`__aeabi_d*`) or libm.
- Code reading.

**Limits:**
- None of this is measured. A static count of call sites says nothing about how often they run.
- The per-engine render times and the E01–E12 runs decide what is worth doing.
- **No item here is an optimisation claim.**

**Background:**
- The Tracker+ CPU (Cortex-M7) has a **single-precision** FPU (`-mfpu=fpv5-sp-d16`).
- Every `double` operation is a software library call of roughly 20–60 cycles. A `float` operation takes 1–14 cycles.
- At 600 MHz one 128-sample block lasts 1 741 497 cycles, so 13 600 cycles per sample frame. That budget covers every voice and every effect.

| ID | Where | What the scan / reading shows | Runs how often | Expected value | Workstream |
|---|---|---|---|---|---|
| H-01 | `JunoSynthVoice.cpp:358–414` (`renderVoiceAudio` → `tick`) | Chorus phase `cph` kept in `double`; per sample: `dadd` and `dcmpge`, plus a `d2f` conversion. 16 soft-double call sites in the function. | **Per sample, per voice**, whenever the chorus is on | **High** for JUNO: likely several hundred cycles per sample at 8 voices. Fix idea: float phase advanced per sample and re-synchronised from the double time once per block. That is not bit-exact, so it needs a DSP_VALIDATION comparison and owner listening. | P1 |
| H-02 | `cr_inst.c:318–330` (`cr_inst_render`, CRAFTY) | Transport position `ppq` in `double` (9 soft-double call sites) | Per block, per instrument | Low (once per 128 samples) | P1 |
| H-03 | `AudioPlayMemory::envelope*`, `envelopeSyncTrackerSeq`, `calculateGlidePitch` | `f2d` → `dmul` → `d2uiz`: millisecond-to-sample conversions in double | Per note or parameter change | Low to medium: many voices retriggering every step (B03) add up | P3 |
| H-04 | `SubSynthVoice` / `ReeseSynthVoice` / `JunoSynthVoice::renderVoiceAudio` | 38 / 33 / 16 call sites of float libm (`powf`, `expf`, `tanf`, `exp2f`), for example JUNO's filter coefficient `exp2` and `tan` (`:335–336`) and REESE's bit-crush `pow(2, …)` (`:564`) | Mostly per block per voice, some per sample (REESE bit-crush path) | Medium. Per-block coefficient maths is fine; any per-sample libm call is a candidate for a table or an approximation, with a DSP check. | P1 |
| H-05 | `envelopeGenerator::calc()` | `i2d` / `ddiv` / `d2f` | Per block per envelope (to confirm) | Low to medium | P3 |
| H-06 | Stock engines (simple analog, fat analog, VA, FM, drum, shaping) | Code is in the prebuilt **proprietary** `synth/lib/libPolyDSP.a` / `libPolySynth.a`; their hot functions already sit in ITC (for example `DrumRackSynth::renderAudioBuffer`, `VAOscillator::renderAddMultiBLEP`) | n/a | They can be measured (E01–E06) but not changed. Only placement (ITC or flash) can be tuned. | P1/P2 |
| H-07 | Link line, `platforms/imx/makefile` | CMSIS-DSP linked as `libarm_cortexM4lf_math.a` on a Cortex-M7; only `arm_sin_q15` is used (2 call sites) | n/a | Very low; an M7 build of the library is not worth a change on its own | P4 |
| H-08 | `core/makefile` | Whole core at `-O2`; no per-file tuning | n/a | Unknown. Per-file `-O3` / `-funroll-loops` on 5–10 hot files is a measured experiment, with the ITC size cost recorded. | P4 |
| H-09 | ITC contents (scan §4) | ITC holds the audio-interrupt path: sequencer micro-step (`Sequencer::play_microStep` 5 988 B), `playerEngine`, sample playback loops, CRAFTY render/filter/reverb, stock-engine kernels. Almost nothing cold was found by name. | n/a | Cold-code relocation gives little. ITC room has to come from the FlexRAM bank split (MEMORY_RECOVERY.md). | P2 |
| H-10 | `TrackerImpl::update` | `engine.updateSdStream()` called 3 times per loop between display, UI and file work | Per main loop | Unknown until the main-loop figures exist | P5 |

## Progress at review 04

| ID | State |
|---|---|
| H-01 JUNO chorus phase | Candidate on `perf/p1-synth-engines`; bit-exact on host (DSP_VALIDATION §2b); speed unmeasured |
| H-04 REESE (crush `pow`, level division per sample) | Candidate on the same branch; bit-exact on host; speed unmeasured. The other libm calls in REESE, SUB and JUNO still need sorting into per-block and per-sample. |
| H-03 / H-05 sample-playback envelope and glide conversions | Located (`play_memory.cpp:570, 1271, 1291`); per note, not per sample. No candidate yet. |
| H-09 scratch buffer | Lifetime analysis started (MEMORY_RECOVERY §6, TWP-042) |

## Progress at review 05

| ID | State |
|---|---|
| H-01 JUNO chorus phase | Validation extended (240.9 M samples bit-exact); a one-unit rounding difference at constructed ties is recorded (TWP-046) |
| H-04 REESE | Automation and timing validated (222.2 M samples bit-exact) |
| H-04 SUB | Candidate for the fold `fmod` (TWP-047); the rest of the loop is already per-tick |
| CRAFTY | Effects already skip when off, except the delay line (TWP-051) |
| H-05 glide conversion | Candidate (TWP-048), exact |
| H-09 scratch buffer | No overlap found by reading; runtime watch added (TWP-042) |
| H-10 SD stream in the main loop | Gap timing added (TWP-050) |
| Compiler | `-O3` size cost known (TWP-049) |

## Next steps

1. Hardware session 1 (HARDWARE_TEST_PLAN.md): per-engine µs and % of period for E01–E12, and B02–B08 for sample playback.
2. Rank H-01, H-03, H-04 and H-05 by measured share of the period. Prototype the top one on its workstream branch, with a host-side bit-exactness or error-bound test where possible.
3. Re-measure on hardware: at least 3 runs, baseline against candidate. Then submit for review.
