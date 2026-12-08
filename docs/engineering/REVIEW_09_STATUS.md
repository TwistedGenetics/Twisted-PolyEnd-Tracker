# Status after Build A passed (review 09 and the accelerated process)

## Hardware record

| Date | Build | Result |
|---|---|---|
| 2026-12-08 | `TrackerPlus_PERF_edea604.ptf` | Did not start (IR-013) |
| 2026-12-08 | **Build A, `TrackerPlus_BOOT_7d78123.ptf`** (SHA-256 `b2649ff6…3f9919`) | **Passed on the owner's Tracker+**: normal start, screen, buttons and pads, sample playback, sequencer, power cycle and restart, no freezes. **First successful hardware validation of the programme.** |

What Build A's pass shows: the CI build pipeline, the release-flag instrumentation, the boot trace and the crash-recorder change all run on real hardware. What it does not show: the cause of IR-013. Build A never contained the profiler data whose placement is the suspected cause. **Build B is the test of that.**

## Builds to run now

Order: **B first, then C.** Same recovery rule for both: during reset-button recovery `/Firmware` holds only `TrackerPlus_Twisted_1.20.1.ptf`.

| Build | Firmware | SHA-256 | CI run, artifact | What the owner does |
|---|---|---|---|---|
| **B** (profiler on, benchmark runner off, boot trace on) | `TrackerPlus_DIAG_d3eacc3.ptf` | `aec9d6c7571457f7dc110e4e0c81a04adfbe2183aaefa09b849fe8e17bbe17e5` | 48180727669, `start-check-package-build-B` | Install, play an existing busy project 2 minutes, stop, wait 30 s; a light one 1 minute; send `/TwistedPerf.txt` and `/TwistedCrash.txt` |
| **C** (B plus the automated benchmark runner) | `TrackerPlus_PERF_64fcf32.ptf` | `cecf83e89a375ba9873eb603099bdc0c9fe1e2a71656e303fed63f9430939dc9` | 48182254683, `hardware-test-package` | Install; 3-minute smoke test runs by itself; then copy `RUN.txt` for the unattended baseline run; send the `PerfBench` folder and `/TwistedPerf.txt` |

Both: firmware source identical (`ebafd6e` plus packaging-only commits), start-up audit passed for Tracker+ and Mini, 11 mandatory tests passed, external RAM `.bss` 0 B, recovery firmware included and hash-checked, verified-write crash-record change included. Tracker+: DTC 352 580 B (+8 against v1.20.1), ITC 128 112 B.

Neither has started on hardware. Build B has never run its profiler on a Tracker; Build C has never run its benchmark runner on one. The figures they return are the **baseline**; they are not improvements.

## Consolidated optimised candidate

Branch `perf/optimised-candidate` (`509f5bf`) = the diagnostic base (`64fcf32`) + P1 + P3:

| Change | Issue | Host evidence |
|---|---|---|
| JUNO chorus phase without per-sample software double | TWP-030 (tie note TWP-046) | bit-exact renders |
| REESE distortion constants per control tick | TWP-041 | bit-exact |
| SUB fold without `fmod` on the common path | TWP-047 | bit-exact |
| CRAFTY ladder/303 gains per control tick; LO-FI reciprocal | TWP-061 | bit-exact, 676 M samples |
| Glide time in whole numbers | TWP-048 | exact, all inputs |
| Wavetable loop counters in locals | TWP-062 | bit-exact, 790-case sample harness |

Not in it, by decision: `-fno-math-errno` (target equivalence unproven), the ITC placement experiment (to be measured first), the granular index form (no evidence it is faster).

CI: run 48182293659, profiling configuration: success. All three products built; start-up audit passed; **15 mandatory tests, 0 failed**; every DSP verdict bit-exact (JUNO, REESE, SUB, CRAFTY and the 790-case sample-player comparison in one build). Tracker+ against Build B: ITC 128 008 B (−104), DTC 352 580 B (same), OC 27 248 B (same), flash 2 314 900 B (−24). `TrackerPlus_DIAG_509f5bf.ptf`, SHA-256 `0d0a3e1a4973da02dc8af2693f05a7334a98d8d980f5d14e546770b35f0953b3`. **Not offered for flashing yet**: it is compared only after the baseline exists.

Comparison plan, with the least owner effort: once B and C have returned baseline figures, the candidate is built in the same two configurations and the owner repeats the same two steps once. No per-change hardware tests. **No CPU claim until then.**

## Review 09 items

| # | Item | Result |
|---|---|---|
| 1 | TWP-064 idle voices: what can be eliminated safely | Analysed by reading (below). Nothing changed yet. |
| 2 | Streamed voices and Akaizer in the sample harness | **Done.** 61 streamed and 42 Akaizer cases; total 790 cases, 70.4 M samples, bit-exact (CI 48180534591). Streamed = the player's streamed read path with an ideal stream; the SD ring buffer itself is not covered. |
| 3 | Chiptune in the DSP comparison | **Not done.** Started (its parameters are plain values, not preset knobs, so it needs its own case table). Next. |
| 4 | Granular envelope index, exact arithmetic, exhaustive validation | **Investigated.** An exact division-free form exists and matches the division for all 3 889 752 300 valid inputs (`tools/perf/test_granular_index.cpp`, mandatory on P3). **Not applied:** it costs two wide multiplies, a multiply and a compare per sample against one hardware divide that finishes early for quotients below 1 000. No reason to expect a gain; to be decided by measurement. |
| 5 | Selective ITC placement of wavetable and granular routines | Sizes: wavetable 500 B; granular six routines 5 892 B (780 to 1 110 B each); all in flash. Called once per block per playing voice. ITC free: 3 376 B. **Experiment** `exp/itc-wavetable` (`0f748d4`, CI 48180534591): wavetable routine in ITC, ITC 127 688 → 128 184 B (+496), builds and passes all 14 mandatory tests. Not adopted. Cache effects cannot be judged without hardware. |
| 6 | Cold routines occupying ITC | The build report now lists all 1 095 routines in ITC (127 536 B). Control-rate routines among the larger ones, about 6.9 KB: `PatchImpl::updateMacroParamValue` 1 272, `AudioPlayMemory::refreshAkaizerParams` 1 196, `VASynth::setFilterType` 580, `FMSynth::setFilterType` 580, `playerEngine::modReverbSend` 576, `modDelaySend` 576, `InstrumentImpl::handleMidiCC` 560, `PatchImpl::updateParamSubscribers` 532, `setMacroValue` 532, `handleNoteOff` 508. Most are in the prebuilt synth libraries, whose placement is set in the linker script, not in source. `refreshAkaizerParams` is the one in Twisted source. No relocation made. |

### TWP-064: what an idle voice's zero block does downstream

| Node | On a zero block | On no block | Can the work be dropped exactly? |
|---|---|---|---|
| Filter, disabled | Sets its two "previous sample" states from the block's last sample (zero) and passes the block on | Returns; states untouched | From the second idle block on, yes: the states are already zero |
| Filter, enabled | Runs the filter on zeros; its state decays | Returns; state frozen | Only once its state has reached zero. Before that the tail would change. |
| Amplifier | Applies gain with a ramp from the previous gain to the current one | Does nothing | The samples stay zero either way, **but the gain ramp finishes during silence today**. If nothing were sent, the ramp would happen at the start of the next note. So the ramp state must still be advanced. |
| Mixer | Adds zeros with a per-channel gain ramp | Skips the channel | Same as the amplifier: the sum is unchanged, the ramp state is not |

Conclusion: sending nothing is **not** safe. What is safe is to mark the block as silent and let each node skip its per-sample loop while still doing its state update (ramp end values; filter only when its state is zero). All of it is integer arithmetic on zeros, so the result is exact by construction, but it touches four nodes and the block structure. It needs a graph-level harness (player, filter, amplifier, mixer together) before it is written, and a baseline figure to show it is worth it. Build B's first log will give that figure.

## Not done this round

Chiptune comparison; graph-level harness; any GUI or SD scheduling change (no figures yet); mutation check of the Akaizer and streamed groups (the script failed for a tooling reason and was not rerun).
