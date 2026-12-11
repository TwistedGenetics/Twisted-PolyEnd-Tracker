# Optimisation Decisions

Each candidate optimisation gets one entry here before any code is written. No candidate has been implemented in Phase 0/1.

## Entry template

```
### OD-xxx <title>
Issue(s):          TWP-xxx / PT-xxx
Hypothesis:        what is slow and why, with the measurement that shows it
Change:            what will be done, files touched
Restrictions check: bootloader / clock / rate / interpolation / bit depth / float flags / formats / sample memory: none touched (or say which and why)
Memory cost:       per region (ITC, DTC, OC, EXTERNAL_RAM, flash)
DSP validation:    which DSP_VALIDATION tests apply
Benchmarks:        which B-runs decide it
Result:            before / after medians, commit hashes
Decision:          proposed / accepted / rejected, by whom, date
```

## Phase 1 decisions (instrumentation, not optimisation)

### OD-000 Profiler and counters stay in release builds; the heavy parts are developer-only
- **Issues:** TWP-001 to TWP-005, TWP-007 to TWP-009
- **Decision (proposed):**
  - Release builds keep the corrected profiler, because the title-bar meter and the Config screen use it.
  - Release builds also keep the failure counters: one increment on failure paths only.
  - The histogram, IRQ-off timing, main-loop timing, heap and stack watch and the SD report are built only with `TWISTED_PERF`.
- **Reason:** The failure counters are free on the normal path, and they give field reports value. The heavier parts change timing and memory, so they stay out of releases.
- **Memory cost (release, measured in CI, Tracker+, `74098ae`):**
  - ITC +32 B
  - **DTC 0 B**
  - SRAM_OC +32 B
  - flash +1 328 B
  - The Profiler object on the heap grows (it is created once at start-up).
  - Source: MEMORY_BUDGET.md §1a.
- **Memory cost (`TWISTED_PERF`, `74098ae`):** ITC +408 B, DTC +8 B and external RAM +10 080 B (two windows and two report slots, static). During calibration only, about 3.9 KB of heap is used and then freed.
- **Status:** Proposed – awaiting review

## Parallel read-only investigation (review 01, additional requirement 10)

The following are kept as notes only. None will be integrated before baseline evidence exists.
- The per-engine render times in profiling builds (TWP-025) are the main tool for choosing between C1 and C3. B05, B06 and E01–E13 will show which engine dominates.
- `PolySynth::update` copies the 128-sample render buffers for each active part (`synth_PolySynth.cpp`, post-fader copy). It is small (about 0.5 KB per part per block). Listed only so it is not re-discovered later.
- `assignPatch` / `setVoiceCount` with the audio interrupt held off (TWP-010): IRQ-off timing now gives the duration and the caller address, which can be decoded with `Twisted_Symbols.zip`.

## Candidate list (not started; ordered by expected value once measured)

| # | Candidate | Issue | Precondition |
|---|---|---|---|
| C1 | Shorten audio-IRQ-off sections in `Synth::assignPatch` / `setVoiceCount` (prepare off-line, swap a pointer with IRQ off) | TWP-010 | B10/B11 show IRQ-off over ~1 ms |
| C2 | Move `Profiler::start/stop` to ITC | TWP-012 | Overhead line shows > 1 % of period |
| C3 | Engine hot loops (CRAFTY, DX7, JUNO) | TWP-015 | B05/B06 show engines dominate |
| C4 | SD streaming prefetch depth | TWP-008/009 | B07/B08 show misses or sync fills |

## Performance Recovery: consolidated candidate after Build F (9 Dec 2026)

Earlier candidate changes (P1 CRAFTY, REESE, SUB; P3 sample player; P4 per-file options) are recorded in their commits and in ISSUE_REGISTER.md. Figures below: ARM harness, instructions per 128-sample block, firmware compiler, no cache timing.

### OD-001 Idle audio graph: skip blocks that cannot change anything
Issue(s):          TASK.md (idle audio graph processing)
Hypothesis:        the master section (send mixers, delay, reverb, track and send mixers, meters, output limiters) ran in full every block: about 83,000 instructions in silence, the same as with sound.
Change:            reverb (`effect_polyverb`, `Polyverb/*`), delay (`effect_shortDelay`), output limiters (`effect_limiter`) skip a silent block once their memory is provably all zero and their filters/gain are settled; only counters, pointers and the reverb LFO move. Reverb ring indices: `x & (size-1)` for the signed `x % size`.
Restrictions check: bootloader, clock, rate, interpolation, bit depth, float flags, formats, sample memory: none touched.
Memory cost:       Tracker+ release ITC +410 B, DTC 0 (counters in padding or OC), OC +8 B; flash: OD-001 and OD-002 together +3,048 B.
DSP validation:    graph bench, 0 of 72 phases differ (output, meters and state).
Benchmarks:        sound 101,298 -> 102,238; tail 82,890 -> 73,671; silence 82,786 -> 46,924; settled silence 82,605 -> 35,712.
Result:            `6aa4c74`
Decision:          provisionally accepted (owner, 10 Dec 2026)

### OD-002 CRAFTY effects a control block at a time
Issue(s):          TASK.md (CRAFTY)
Hypothesis:        chorus, reverb and OTT were called once a sample each, reloading their state every sample.
Change:            `cr_fx_*_block` over the 16-sample control block, the per-sample code unchanged; `control()` kept out of the ITC render.
Restrictions check: none touched.
Memory cost:       Tracker+ ITC +338 B; DTC, OC, SDRAM 0.
DSP validation:    CRAFTY 0 of 288 differ.
Benchmarks:        CRAFTY mean 153,498 -> 148,636 (v1.20.1 171,499: -13.3%).
Result:            `6d190b0`
Decision:          provisionally accepted (owner, 10 Dec 2026)

## Next consolidated candidate (10 Dec 2026, TASK.md)
ITC, Tracker+ release (local build, firmware compiler): checkpoint 129,896 B used (1,168 B free) -> 125,696 B (5,368 B free).

Verification of `89fbe46` (10 Dec, second instruction; Claude's checks, for review):
- ARM: re-run, 0 of 774 differ (CRAFTY 288, JUNO/REESE/SUB 360, graph 72, voice 54). Profiling build ITC 126,136 B (4,928 B free).
- Silent mark: `reserved1` has no other user; set only after `memset`; every object downstream of a voice either clears it (`receiveWritable`, `allocate`) or only reads a read-only block (scan of all `receiveReadOnly` users). Skip paths leave the state the full path leaves: filter (bypass, zero state, `silentCycle` only with unchanged parameters; overdrive and all five saturations map 0 to 0), gain ramps (`previous = target` on every `applyGain*` path), meter (`count`). Open: mixer, pool exhausted, silent shared block first, a sounding input later: the fast path drops that mixer's block where the full path mixed it (`allocation_failures` in TwistedPerf.txt shows whether this can happen).
- Relocation (tools/perf/reloc_check.py on the image): all 289 moved functions in flash; none called directly from code outside the moved set except 146 parameter-handler lambdas (called only through `onParamChange`: knob, MIDI CC, macro FX, patch assignment); their other held addresses are 26 `std::visit` tables used only by moved functions and 4 static initialisers (before main). No code programs the flash at run time, so flash code is always executable: the risk is timing on parameter events, not a fault. OD-005 functions are all in ITC; two per-block helpers stay in flash: `AudioEffectShortDelay::twIdleSkip` (since OD-001) and `envelopeGenerator::calcSyncSeq` (GCC's `.part.0` clone, called from `calc()`).
- Owner package, Build G: CI run 48525753023, branch `pkg/candidate-4` `bf83d23` (packaging only; the script refuses a firmware source other than `89fbe46`). Profiler on, runner off, no CRAFTY stage timing. `TrackerPlus_DIAG_bf83d23.ptf` SHA-256 `4ee0eb0bb5eb58ed0a8aebbd93d1c2ffaa841405675009d097b8b7f0eb02cb7c`; recovery v1.20.1 `3c44815d...dc32da`; ITC 126,136 B (4,928 B free). Mandatory tests pass; package checks ALL OK / RECOVERY CARD OK. Not cleared for flashing until reviewed.
- Follow-ups proposed on `perf/after-build-g` (not in Build G): OD-007 and the OD-003 mixer fallback (entries there).

### OD-003 Idle sample voices: skip work that cannot change a zero block
Issue(s):          TASK.md (idle sample voice optimisation)
Hypothesis:        an idle AudioPlayMemory sends a block of zeros every block; bit depth, filter, two amplifiers, meter and three mixers per channel process it in full (16 chains).
Change:            the idle block is marked silent (`audio_block_t::reserved1`; allocate() and receiveWritable() clear it). Marked blocks pass through; only the state the full path would leave is updated (gain ramps, filter bookkeeping, meter count). Filter: also skips when the last zero block left its circling integer state unchanged with zero output and the parameters unchanged. Mixer: empty inputs skipped before receiving.
Restrictions check: none touched. Under audio-block exhaustion (80 blocks) the fast paths allocate fewer blocks than the full path.
Memory cost:       ITC +376 B; DTC +64 B (a flag per filter).
DSP validation:    voice_bench (new, in compare_arm.sh): 0 of 54 phases differ (outputs, meters, every object's state); graph 0 of 72. Mutation check: each fast path broken on purpose is detected.
Benchmarks:        voice bench mean 271,158 -> 161,892 (sound 274,916 -> 200,998; idle 268,613 -> 146,966; settled idle 268,382 -> 97,730). Graph sound 102,238 -> 102,215.
Result:            `5146532`
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

### OD-004 Cold library code out of ITC
Issue(s):          TASK.md (cold-code relocation, fast-memory recovery)
Change:            platforms/imx/linker/itc_cold.ld: 289 functions (11,080 B) from libPolyDSP/libPolySynth, which the linker script puts in ITC whole: setters, model and patch set-up, container growth, static initialisers, their std::visit thunks. Not reachable by direct call from per-block code, not address-taken (tools/perf/itc_cold_scan.py).
Restrictions check: none touched; placement only. They run from flash when a parameter, patch or instrument changes.
Memory cost:       ITC -11,552 B.
Result:            `e7b4553`
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

### OD-005 Per-block code from flash into ITC (cache efficiency)
Issue(s):          TASK.md (cache efficiency)
Hypothesis:        code called every block from ITC through veneers runs through the 32 KB I-cache the UI shares.
Change:            envelope generators (`calc`, `getOut`, `handleUpdateEnvelope`, `calcLfoBasedEnvelope`, amp and wavetable LFO refresh) and the idle paths of reverb, delay, limiters (`processSilence`, `twIdleAfter`, `twIdleBlock`) to ITC.
Restrictions check: none touched; placement only.
Memory cost:       ITC +6,976 B.
Benchmarks:        none possible on the emulator (no cache model): hardware only.
Result:            `89fbe46`
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

### OD-006 CRAFTY shared effects as an Eco mode (investigation only, not implemented)
Issue(s):          TASK.md; STATUS "waiting on" proposal
Findings:          each CRAFTY voice is a whole instance with its own delay, chorus, reverb, OTT. ARM harness, removing stages: effects 56,606 of 148,636 instructions per block (38%; factory presets 80,023 of 179,483); reverb 43,720, delay 9,502, chorus 1,794, OTT 1,558. One shared chain per track saves (voices - 1) x that: 4 voices (the pool) about 170,000-240,000 instructions per block.
Sound:             changes it: OTT and the output soft clip act on the sum; per-voice chorus phases and delay glides become one; tails outlive voice stealing.
Proposal:          a global setting (no project format change), Original the default and bit-exact (ARM 0 differ), Eco the shared chain. Needs owner approval before any implementation.
Also found:        the reverb is most of it; an OD-001-style skip (zero input, provably silent reverb) would be bit-exact. How often it applies is not measured yet.
Decision:          awaiting owner

## After Build G (proposed, 10 Dec 2026; branch `perf/after-build-g`, not built in CI, not in Build G)
ITC, Tracker+ release (local build): 125,696 B -> 126,512 B (+816 B; 4,552 B free).

### OD-007 CRAFTY reverb: a bit-exact silence path
Issue(s):          TASK.md (continue the bit-exact CRAFTY reverb silence investigation; OD-006 "also found")
Change:            `cr_fx_reverb_block`: `vquiet` counts the samples since a line or diffuser was written with anything but 0. With all of them zero, the lengths settled and an input of zeros (either sign), a sample moves only the loop filters, the lines' write values (zeros), the pointers and the sweep, and both outputs are +0; a non-zero write hands the rest of the block to the full path. Zero tracking runs only for blocks with zero input and zero output (the written slots read back a pair at a time).
Restrictions check: none touched. CRAFTY state +8 B per instance (external RAM).
Memory cost:       ITC +800 B (reverb block 3,448 -> 4,248 B); flash +280 B.
DSP validation:    CRAFTY 0 of 320 differ: 32 new tail cases (a note and its ending rendered as CraftySynthVoice renders it, until 2 s of quiet, at most 1,500 blocks). All engines, graph and voice: 0 differ.
Benchmarks:        tails of the 17 presets with reverb: mean 249,894 -> 243,291 (-2.6%). Where the reverb falls silent inside the window (9 presets; 4-46% of its control blocks) -0.7% to -14.6%; where it outlasts the window +0.1% to +0.7%. Sounding cases 148,635 -> 148,740.
How often:         only while a CRAFTY voice is still rendered after its reverb has gone to exact zero: at most the last ~1.9 s of each note's 2 s quiet window; long DECAY and the sustaining modes never reach it.
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

### OD-003 follow-up: a mixer with the block pool exhausted
Change:            the first input with sound after a shared zero block becomes the output block when that block is the mixer's alone, as in the full path; nothing is allocated. Before, an allocation at the end could fail and lose a mix the full path makes.
DSP validation:    voice 0 of 54, graph 0 of 72 differ.
Benchmarks:        voice mean 161,892 -> 161,898.
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

## After Build G hardware results (10 Dec 2026, TASK.md: worst case first)
Branch `perf/optimised-candidate`: `5c7a615` (OD-007, OD-003 follow-up) taken in, then the changes below. ITC, Tracker+ release (local build): 126,512 B -> 128,880 B (+2,368 B; 2,184 B free). DTC, OC, external RAM unchanged.
ARM (compare_arm.sh against `1dff845`): CRAFTY 0 of 350 (30 new reverb cases: every mode, saturating and sustaining settings, SIZE moved mid-note), JUNO/REESE/SUB 0 of 120 each, graph 0 of 72, voice 0 of 54.

### OD-008 CRAFTY sounding path: the reverb and the oscillators
Issue(s):          TASK.md (peak CPU; worst case first)
Finding:           a CRAFTY voice is the heaviest thing a block can hold: up to 300,599 instructions a block (heavy presets, 4 pairs, reverb on), 4 voices in the pool. With the reverb on, it took 1,020-1,110 instructions a sample, about half the voice (instruction trace on the emulator, by source line).
Change:            reverb: `tap` always inlined (it was a call into flash, 8 a sample; the chorus's 2 too); the copy into the butterflies and the mode's feedback permutation written out (3 permutations in the table; any other takes the old loop); the bloom modes' line loop written out, its multiply-adds and weights as the fused operations the firmware's compiler formed (`CR_FMA`: fused on the Cortex-M7, the plain expression on the host, whose checks build without contraction). Oscillators: each pair's 4 wave pointers once a control block, not every sample; `wrap1` returns at once when the phase is already in [0, 1) (the tests after it leave such a phase as it is, -0 and NaN included); one integer selector for the 5 "ba > 0 && bm == n" tests.
Restrictions check: none touched. Same arithmetic in the same order; placement unchanged.
Memory cost:       ITC +2,368 B (reverb block +1,912, of which the bloom loop 1,080; render +464).
DSP validation:    ARM 0 differ (above); host DSP checks 0 differ. Mutation check: line 5's bloom weight rounded unfused: 28 of 350 cases differ.
Benchmarks:        reverb alone (emulator, per sample): 1,020-1,110 -> 778-871 (-18% to -28%; bloom modes most). CRAFTY bench: mean 157,119 -> 140,103 (-10.8%), heaviest case 300,599 -> 261,458 (-13.0%) instructions a block. Hardware: not measured.
Result:            this commit
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

### OD-009 Where the slowest block's time goes (developer builds only)
Change:            TWISTED_PERF builds mark the end of MIDI, the sequencer and the engine update in the audio callback; TwistedPerf.txt gains `audio_slowest_block_us` (the slowest block's four parts) and `audio_part_max_us` (each part's own maximum). Release builds unchanged.
Why:               Build G's 99.6% peak (167 blocks above 80%, mean 55%) cannot be traced to a part from the summary; the next consolidated run shows it.
Decision:          provisionally accepted (ChatGPT review, 10 Dec 2026)

## Final optimisation pass after Build H (10 Dec 2026, TASK.md: engineering review and final optimisation)
Branch `perf/optimised-candidate` on `2bf269f` (Build H's source). Local builds on the firmware's compiler:

| Build | ITC before (Build H) | ITC now | Free | DTC |
|---|---|---|---|---|
| Tracker+ production (release) | 128,880 B | 127,816 B (-1,064) | 3,248 B | +104 B (OD-010, OD-013) |
| Tracker+ diagnostic (TWISTED_PERF, no runner) | 129,344 B | 128,440 B (-904) | 2,624 B | +104 B |
| Tracker Mini | 128,872 B | 127,808 B (-1,064) | 3,256 B | +104 B |

OC and external RAM unchanged; heap unchanged. Flash +9.5 KB (veneers from flash code to the library routines now in ITC; flash is 14% used). Original Tracker builds (RAM +64 B).
ARM (compare_arm.sh against `1dff845`): CRAFTY 0 of 350, JUNO, REESE, SUB 0 of 120 each, graph 0 of 72, voice 0 of 54, softclip 0 of 6,000 blocks. No figure here is a CPU saving until hardware shows it.

### OD-010 Sequencer clock: no soft double arithmetic every block and micro-step
Finding:           the Tracker+ FPU is single precision, so `Sequencer::tick`'s double arithmetic runs in libgcc routines in flash, through veneers: every block a division pair for the step period, a multiply for the block length and conversions; every micro-step (13-22 a block) two subtractions, two compares, an addition and a conversion for the MIDI clock offset.
Change:            the period and the block length are worked out again only when an input changes (tempo, swing on/off and its correction, block length: compared bit for bit, so the cached doubles are the ones the same expression gives); the MIDI clock offset is worked out in `sendMidiClock`, only when a clock is sent, from the block length and accumulator the micro-step left (`midiSetClockSubBlockTiming`). Per micro-step there remain one subtraction and one compare. `TwistedSeqClock.h`; `getCurrentTempo` into ITC (every block).
Restrictions check: timing unchanged: the same micro-steps in the same blocks and the same clock offsets (`tools/perf/test_seq_clock.cpp`, mandatory: 400 runs, 30 million micro-steps, tempo and swing changing mid-run, 0 differ).
Memory cost:       ITC +328 B (tick +212, sendMidiClock +84, `midiSetClockSubBlockTiming` 32); DTC +49 B (the cache in `sequencer`, the clock statics).

### OD-011 Small flash functions called from ITC audio code, into ITC
Finding:           ITC audio code called 220 functions in flash through 8-byte veneers. Many are a few bytes and run every block or every note: the audio interrupt's enable and disable (every note-on and note-off, several times), envelope state getters and setters (`playerEngine::update`, every block and track), stream and delay setters (`audioEngine::update`), `memset`, `memcmp` (the polydsp engines' note and pitch code, 49 call sites), `memmove`, CRAFTY's `cr_band`, `cr_om_of`, `cr_wt_scale`.
Change:            every such callee of up to 64 bytes that calls nothing else in flash: 41 by section in `platforms/imx/linker/itc_hot.ld` (generated by `tools/perf/itc_hot_scan.py --ld 64`), 14 by `AUDIO_CORE_RAM` where they share a section (`fabsf` cannot move: its unwind entry cannot reach ITC). Placement only. Afterwards no ITC code calls into flash that did not before (scan of both images).
Memory cost:       ITC about +740 B of code, -472 B of veneers (220 to 161).

### OD-012 Main-loop-only code out of ITC
Change:            the 33 ITC functions that `itc_cold_scan.py` finds unreachable from any interrupt (1,890 B: note-on set-up for the preview path, `envelopeSwitchPhase`'s out-of-line copy, sequencer helpers whose interrupt-path copies are inlined, `applyGainThenAdd(int16_t*)`) lose `AUDIO_CORE_RAM`. 10 B remain.
Check:             the scan of the new image: no ITC code calls any of them; no new veneer from ITC to flash.
Memory cost:       ITC -1,890 B.

### OD-013 Synth parts: the post-fader gain's powf once per gain change
Finding:           `PolySynth::update` converted each active part's gain from dB with `powf` (from flash) once per channel every block (`saturateSoftClip`).
Change:            the linear gain is kept per part until the gain changes (bit for bit) and the same loop runs with it (`TwistedSynthGain.h`).
DSP validation:    `tools/perf/arm/softclip_check.cpp` on the firmware's compiler and the emulated Cortex-M7 (in compare_arm.sh): 6,000 blocks with gains changing, specials included, 0 differ.
Memory cost:       DTC +40 B (`engine`: three parts); ITC about +0.

### OD-014 Production candidate and diagnostic build
Change:            the production candidate is the ordinary build (no `TWISTED_PERF`): the corrected meter, the failure counters (OD-000) and the crash and freeze recorder stay; the histogram, part timing, SD report, IRQ-off timing and benchmark runner are not in it. New workflow option `diag_too` builds the diagnostic Tracker+ firmware (profiler on, runner off) from the same source in the same run (`TrackerPlus_DIAG_<sha>.ptf`), so one run gives both. CRAFTY Eco mode (OD-006) stays deferred.
Owner package:     OD-010 to OD-014 provisionally accepted (ChatGPT, 10 Dec). `pkg/production-fd914ed` (`767e8ff`, packaging only), CI 48672961216, firmware from exactly `fd914ed`: production `TrackerPlus_CE_fd914ed.ptf` identical to the reviewed file (`09a984ee…bfe0050`), diagnostic `TrackerPlus_DIAG_fd914ed.ptf` (`3a39d7d4…bfe342d0`, ITC 128,440 B), recovery v1.20.1 (`3c44815d…dc32da`), MANIFEST.sha256, INSTRUCTIONS.html. Checked on both images (`tools/perf/package/check_image.py`): crash recorder entry points, fault vectors 3–6 pointing at it, report strings; no benchmark runner; profiling absent in production, present in diagnostic. Clock set-up, Tracker+ memory map, heap and stack sizes and `SAMPLE_MEMORY_SIZE` as v1.20.1. Finding: TWP-067 heap-damage recording (`twCrashHeapDamaged`) is reached only from the profiler's memory watch, so it is in the diagnostic build only; production keeps the checked heap walk on its out-of-memory path.

### Not done (diminishing returns or needs approval)
- The sequencer's 400-494 µs is event work at step boundaries (note-on and note-off into sample voices and synth parts), not the per-micro-step code (already in ITC). Its flash code (about 1.8 KB per sample note-on, `switchRowStep` 1,164 B) would need most of the recovered ITC for an unmeasured cache gain; the split between sample note-ons, synth note-ons and the rest is not measured.
- More ITC needs a FlexRAM bank (MEMORY_RECOVERY.md option A), which now cannot come from the heap: it would need about 24 KB of DTC static data moved out. Owner decision.
