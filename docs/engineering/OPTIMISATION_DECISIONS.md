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
- **Memory cost (release, measured in CI, Tracker+):**
  - ITC +24 B
  - DTC +32 B
  - flash +1 104 B
  - The Profiler object on the heap grows by about 80 B.
  - Source: MEMORY_BUDGET.md, `23f2099` against `27e1349`.
- **Memory cost (`TWISTED_PERF`):** DTC +40 B and flash +6 488 B against the baseline. On the heap: a 1 604 B histogram, a 3 072 B report buffer while a report waits, and about 250 B of main-loop stats inside the Profiler object.
- **Status:** Proposed – awaiting review

## Candidate list (not started; ordered by expected value once measured)

| # | Candidate | Issue | Precondition |
|---|---|---|---|
| C1 | Shorten audio-IRQ-off sections in `Synth::assignPatch` / `setVoiceCount` (prepare off-line, swap a pointer with IRQ off) | TWP-010 | B10/B11 show IRQ-off over ~1 ms |
| C2 | Move `Profiler::start/stop` to ITC | TWP-012 | Overhead line shows > 1 % of period |
| C3 | Engine hot loops (CRAFTY, DX7, JUNO) | TWP-015 | B05/B06 show engines dominate |
| C4 | SD streaming prefetch depth | TWP-008/009 | B07/B08 show misses or sync fills |
