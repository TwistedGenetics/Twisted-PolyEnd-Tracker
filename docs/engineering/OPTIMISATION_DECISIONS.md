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

## Decisions at review 05

| Decision | Reason | Issue |
|---|---|---|
| Keep the JUNO candidate, with its rounding-tie difference declared | Renders are bit-exact; the difference is one unit in the last place of the phase in a constructed case. Left for the reviewer and owner to accept or reject. | TWP-046 |
| Keep REESE as it is; withdraw the "delayed by a block" limit stated at review 04 | A setting cannot change inside a tick; automation renders are bit-exact | TWP-041 |
| SUB: change only the fold | The rest of the loop is already per-tick | TWP-047 |
| CRAFTY: no change | The one saving found alters what is heard | TWP-051 |
| Adopt no compiler option | Size cost known, speed unknown | TWP-049 |
| Make no scheduling change | No figures yet | TWP-050 |
| Make no memory-map change | Not approved, and no figures yet | TWP-031, TWP-042 |
| Put the runner's decisions in firmware-free code | So they can be tested without a Tracker | TWP-044 |
| Ship a card that can only run the smoke test | Review 04 | TWP-045 |
