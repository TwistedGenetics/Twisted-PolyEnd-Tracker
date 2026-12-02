# Hardware Test Plan – session 1 (owner)

This plan needs the owner's Tracker+ and about 2 hours. It is the first hardware evidence for the programme. **No result in it is a performance improvement.** It measures the baseline, what the instrumentation itself costs, and whether audio is unchanged.

## Firmware

Check every file against its SHA-256 before flashing.

| Label | File | SHA-256 | Where |
|---|---|---|---|
| A – recovery / baseline | `TrackerPlus_Twisted_1.20.1.ptf` | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` | Release v1.20.1 |
| B – release instrumentation | `TrackerPlus_CE_74098ae.ptf` | `83aa73405808f755de839d1b3ef871061fc9693ca4c390d55e349184dc269759` | CI run 46888389562, artifact `polyend-tracker-ce-firmware` |
| C – profiling build | `TrackerPlus_PERF_74098ae.ptf` | `a9d12665df4d7e84e434ebe8fdfbf2d2ce8dc322a31019f33379956bb81d2e8a` | CI run 46888395621, artifact `polyend-tracker-ce-firmware` |

**C is never a release.** Go back to A when the session ends.

## Steps

1. **Prepare.**
   - Back up the SD card.
   - Generate the sample set and copy it to `/PerfBench/Samples`.
   - Build PB01, PB03, PB05, PB06 and PB07 (BENCHMARK_PROJECTS.md) on firmware A, then save them.
2. **Smoke test** (review 01, additional requirement 8), on A, then B, then C:
   - Play PB03, PB05 and PB07 for 1 minute each, with headphones.
   - Note any click, dropout, stuck note or UI stall.
   - Export PB03 and PB05 to WAV with the Tracker's Export. Keep the files as `<label>_PB03.wav` and so on.
   - On A, export each project **twice**, to confirm that exports repeat exactly. If they do not (for example because of randomised parameters), the export comparison cannot be used, so note it.
3. **Instrumentation cost** (IR-005).
   - On A, B and C: play PB03 for 3 minutes, then read the audio usage figures (average and maximum) on the Config page that shows them. Write them down. Also note the title-bar meter colour.
     - A uses the old meter, so its numbers are only approximate.
     - B and C use the corrected one.
   - On C only: copy `/TwistedPerf.txt` from the card. Its `profiler_cost_cycles` line is the on-target cost of the meter, the window, the handoff, the reset and an engine record.
4. **Baseline runs on C.**
   - B01: leave the unit stopped for 2 minutes.
   - B03, B05, B06, B07: 3 runs each.
   - Copy `/TwistedPerf.txt` after each set.
5. **Return** these to the developer:
   - the `/TwistedPerf.txt` files
   - the smoke-test notes
   - the meter readings
   - the exported WAV files
   - the unit's hardware revision and SD card model
   - `/TwistedCrash.txt`, if one appeared
6. **Restore** firmware A.

## Pass criteria for this session

- **Smoke test:** B and C sound the same as A.
- **Exports:** if A's exports repeat exactly, B's and C's must be bit-identical to A's. Export runs in render mode, where the profiler and engine timing do nothing and the counters only count failures, so any difference is a defect.
- **Reports:** `report_telemetry` shows `dropped 0, lost 0` in every C report, and `audio_blocks` equals the histogram total.
