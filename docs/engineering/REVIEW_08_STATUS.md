# Review 08: status

Nothing has started on hardware yet. Build A is unchanged and has not been rebuilt (approved package: CI run 48171851153). Builds B and C are on hold.

| Review 08 asked for | Done | Evidence |
|---|---|---|
| Deterministic `AudioPlayMemory` host-rendering harness | **Built.** The firmware's own sample player and envelope, rendered on the build machine; baseline against candidate, every sample; mandatory in CI on P3. | DSP_VALIDATION.md §2c; `tools/perf/dsp/render_sample.cpp`, `compare_sample.py`; 687 cases, 62.3 M samples |
| Covers forward/reverse, granular envelope, granular pitch and modulation, wavetable, loop boundaries, mono/stereo, slice and beat-slice, glide, extremes | All nine, in named groups | Same |
| Proceed with TWP-062 (wavetable local counters) | **Implemented** on P3 (`88cceb8`); bit-exact; two deliberate faults detected | ISSUE_REGISTER TWP-062 |
| Implement and validate the granular candidates | **No candidate.** With the harness in place the granular loops were read again: the envelope index costs one integer division per sample and nothing else stands out; no bit-exact change worth making was found. The same local-counter change as TWP-062 could be applied to the six granular loops, but they call back into the object mid-loop, so it waits until TWP-062 has been timed on hardware. | — |
| CRAFTY zero-mix delay | Investigated: nothing can be skipped without losing delay state. Closed, no change. | TWP-051 |
| Audio graph source investigation | Begun. One finding: idle sample voices still send a block of zeros through filter, amplifier and mixers. Unmeasured; no change. | TWP-064 |
| GUI and SD scheduling, no speculative changes | No change made. Still waiting for main-loop figures from hardware. | — |
| CRAFTY candidates accepted for further validation; +64 B approved | Recorded. Sample capacity unchanged. | TWP-061 |

## CI this round

One run: `perf/p3-sample-playback` `88cceb8`, CI run 48178209798: success. All three products built; start-up gate passed; 13 mandatory tests, 0 failed; sample-player comparison 687 cases, 62 258 688 samples, **0 differ**. Tracker+: flash 2 301 724 B (+16), ITC 127 688 B, DTC 352 572 B, OC 27 244 B, all RAM regions unchanged. Firmware `TrackerPlus_CE_88cceb8.ptf`, SHA-256 `6299dd83bd8a1e08e144d282037a3788e3211d8c4017392fbccfc78ec0443c5c` (not for flashing).

## A placement fact from the new build report

The report now lists where each sample-player routine lives. The envelope, `update` and the Akaizer routine are in fast RAM (ITC). **The wavetable routine and all six granular routines run from flash** (780 to 1 110 B each). ITC has 3 376 B free, so they cannot all move, and moving any is a FlexRAM-contents change that needs approval. Recorded as a question for the hardware figures: if granular or wavetable voices measure slow, placement is the first thing to look at, before any change to their arithmetic.

## Harness validity

The comparison was checked for sensitivity with five deliberate faults, each detected (DSP_VALIDATION.md §2c). The deliberate-failure switch (`TW_SELFTEST_BREAK=sample`) makes the script fail, checked locally.

What the harness does not cover: streamed (SD) voices, the Akaizer play mode, and the filter and effects after the player.

## Next

1. Owner: Build A hardware test (package of CI run 48171851153).
2. Developer: the audio graph (measure TWP-064 with the first profiling build that runs); Chiptune into the engine comparison; streamed voices into the sample harness.
