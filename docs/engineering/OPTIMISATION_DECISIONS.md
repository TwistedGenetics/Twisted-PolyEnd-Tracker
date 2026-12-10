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

### OD-003 Idle sample voices: skip work that cannot change a zero block
Issue(s):          TASK.md (idle sample voice optimisation)
Hypothesis:        an idle AudioPlayMemory sends a block of zeros every block; bit depth, filter, two amplifiers, meter and three mixers per channel process it in full (16 chains).
Change:            the idle block is marked silent (`audio_block_t::reserved1`; allocate() and receiveWritable() clear it). Marked blocks pass through; only the state the full path would leave is updated (gain ramps, filter bookkeeping, meter count). Filter: also skips when the last zero block left its circling integer state unchanged with zero output and the parameters unchanged. Mixer: empty inputs skipped before receiving.
Restrictions check: none touched. Under audio-block exhaustion (80 blocks) the fast paths allocate fewer blocks than the full path.
Memory cost:       ITC +376 B; DTC +64 B (a flag per filter).
DSP validation:    voice_bench (new, in compare_arm.sh): 0 of 54 phases differ (outputs, meters, every object's state); graph 0 of 72. Mutation check: each fast path broken on purpose is detected.
Benchmarks:        voice bench mean 271,158 -> 161,892 (sound 274,916 -> 200,998; idle 268,613 -> 146,966; settled idle 268,382 -> 97,730). Graph sound 102,238 -> 102,215.
Result:            `5146532`
Decision:          proposed

### OD-004 Cold library code out of ITC
Issue(s):          TASK.md (cold-code relocation, fast-memory recovery)
Change:            platforms/imx/linker/itc_cold.ld: 289 functions (11,080 B) from libPolyDSP/libPolySynth, which the linker script puts in ITC whole: setters, model and patch set-up, container growth, static initialisers, their std::visit thunks. Not reachable by direct call from per-block code, not address-taken (tools/perf/itc_cold_scan.py).
Restrictions check: none touched; placement only. They run from flash when a parameter, patch or instrument changes.
Memory cost:       ITC -11,552 B.
Result:            `e7b4553`
Decision:          proposed

### OD-005 Per-block code from flash into ITC (cache efficiency)
Issue(s):          TASK.md (cache efficiency)
Hypothesis:        code called every block from ITC through veneers runs through the 32 KB I-cache the UI shares.
Change:            envelope generators (`calc`, `getOut`, `handleUpdateEnvelope`, `calcLfoBasedEnvelope`, amp and wavetable LFO refresh) and the idle paths of reverb, delay, limiters (`processSilence`, `twIdleAfter`, `twIdleBlock`) to ITC.
Restrictions check: none touched; placement only.
Memory cost:       ITC +6,976 B.
Benchmarks:        none possible on the emulator (no cache model): hardware only.
Result:            `89fbe46`
Decision:          proposed

### OD-006 CRAFTY shared effects as an Eco mode (investigation only, not implemented)
Issue(s):          TASK.md; STATUS "waiting on" proposal
Findings:          each CRAFTY voice is a whole instance with its own delay, chorus, reverb, OTT. ARM harness, removing stages: effects 56,606 of 148,636 instructions per block (38%; factory presets 80,023 of 179,483); reverb 43,720, delay 9,502, chorus 1,794, OTT 1,558. One shared chain per track saves (voices - 1) x that: 4 voices (the pool) about 170,000-240,000 instructions per block.
Sound:             changes it: OTT and the output soft clip act on the sum; per-voice chorus phases and delay glides become one; tails outlive voice stealing.
Proposal:          a global setting (no project format change), Original the default and bit-exact (ARM 0 differ), Eco the shared chain. Needs owner approval before any implementation.
Also found:        the reverb is most of it; an OD-001-style skip (zero input, provably silent reverb) would be bit-exact. How often it applies is not measured yet.
Decision:          awaiting owner
