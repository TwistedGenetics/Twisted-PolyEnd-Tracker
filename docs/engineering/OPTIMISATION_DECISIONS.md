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
Decision:          proposed

### OD-002 CRAFTY effects a control block at a time
Issue(s):          TASK.md (CRAFTY)
Hypothesis:        chorus, reverb and OTT were called once a sample each, reloading their state every sample.
Change:            `cr_fx_*_block` over the 16-sample control block, the per-sample code unchanged; `control()` kept out of the ITC render.
Restrictions check: none touched.
Memory cost:       Tracker+ ITC +338 B; DTC, OC, SDRAM 0.
DSP validation:    CRAFTY 0 of 288 differ.
Benchmarks:        CRAFTY mean 153,498 -> 148,636 (v1.20.1 171,499: -13.3%).
Result:            `6d190b0`
Decision:          proposed

