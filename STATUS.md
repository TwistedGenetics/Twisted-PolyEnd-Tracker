# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/ and docs/tasks/._
_Updated 23 Dec 2026 (wrap). **Resume from docs/tasks/phase2-crafty-review-2026-12-23.md** (on `feature/phase2-candidate`): `fc60c05` is reviewed, built and packaged; ChatGPT's final review of the build comes next, then Jamie's hardware test. `9254890` stays the tested build._

## Now
- `main` `1dff845` = released v1.20.1; nothing from Performance Recovery or Phase 2 is merged. Phase 2: branch `feature/phase2-candidate`, firmware source `f92b542`, package `pkg/phase2-f92b542` `6581342`, CI 48974481782 green. `f92b542` contains all of `fd914ed`, which contains all of Build H's source `2bf269f`. The fixes (`fix/phase2-ui`, then `fix/phase2-crafty` on top) are **not yet merged into it**
- **`9254890`** (`fix/phase2-ui`): `f92b542` plus the display fixes TWP-070, 071, 072. ChatGPT's independent review PASS (23 Dec). Package `pkg/phase2-fixes-9254890` `7df291c`, CI **51208069592**, production SHA-256 `9799dd30…`, diagnostic `ddafaea5…`. Results: docs/tasks/phase2-fixes-review-2026-12-22.md (on `feature/phase2-candidate`)
- SUB2's (and SUB's) factory presets are in **Edit → first tile → Preset**; **Load** lists saved patches only
## Hardware record (Tracker+; accepted results are not repeated)
| Build | Firmware source | Result |
|---|---|---|
| First profiling build, 3 Dec | `edea604` | Did not start (IR-013). v1.20.1 restored by the reset button: recovery proven |
| A, 8 Dec | `7d78123` | PASSED |
| B, 8–9 Dec | `d3eacc3` | Started and played; 2 synth-selection crashes (TWP-067) |
| D, 9 Dec | `99e10b2` | PASSED initial stability: 243,903 blocks, peak 96.9%, 0 faults, 0 overruns, 11 late callbacks (raw log checked) |
| E, 9 Dec | `d5fc1cb` | PASSED: 99,655 blocks, peak 100% (rounded), 0 faults, overruns, late callbacks |
| G, 10 Dec | `89fbe46` | PASSED: 63,677 blocks, mean 55%, peak 99.6%, longest interrupt hold 3.52 ms, 0 faults |
| H, 10 Dec | `2bf269f` | PASSED, no repeat (ChatGPT): 198,006 blocks, mean 60.3%, peak 93.8%, hold 2.37 ms, 0 faults |
| Production candidate | `fd914ed` | Owner reports normal use fine ("all seems fine", 22 Dec); awaiting ChatGPT's acceptance |
| Phase 2, 22 Dec | `f92b542` | **2 FAILED:** Mutate percentage (TWP-070), SUB2 presets (TWP-071). Accepted: busy and light playback, swing, part volume, NOTE shortcuts, CRAFTY Library, existing SUB. Raw log checked: 16,570 blocks, mean 53.3%, peak 85.1%, 0 overruns, 0 late, 0 faults; hold 1.55 ms playing, 3.10 ms before playback |
| Phase 2 fixes, 23 Dec | `9254890` | **PASSED for the tested workload** (raw log checked): 188,223 blocks, mean 27.9%, peak 49.1%, 0 overruns, 0 late, 0 faults; hold 1.71 ms before playback. SUB2 loaded but almost silent (0.6 µs a block) |
- Never run: C (benchmark, on hold), F (not authorised). Clock measured at 720 MHz (B, D raw logs; E, G reported): TWP-069's measurement is done
## Position after the `9254890` session
- **Passed:** Mutate percentage (TWP-070), SUB2 preset access and section labels (TWP-071), CRAFTY Library browsing, swing, part volume, NOTE shortcuts, existing SUB, general playback
- **Implemented, awaiting final review and hardware (`fc60c05`; all three faults are in `9254890`):** Save As label (TWP-073); wavetable files lost by library presets (TWP-074, bank version 2); false "damaged preset" (TWP-075). Package `pkg/phase2-crafty-fc60c05` `958ae0f`, CI **51398627006**, production SHA-256 `aa91005e…`, diagnostic `bf23e576…`. Results, limits, downgrade steps and hardware checklist: the review above
- **Untested:** MIDI clock in and out (no equipment); a synth patch loaded during playback; SUB2 sounding at full load; not named in the results: copied pop-up text (TWP-072), SUB2 preset after save and reload, CRAFTY preset with the banks renamed away; time to read wavetables from the card; "Edit > Save As keeps all" · **Under investigation:** which table file caused the owner's warning (Jamie is checking)
- **Deferred:** TWP-068 long holds (closed library); CRAFTY DC blocker; OD-006; FlexRAM
- Not needed again: Builds A–H, recovery flashing, clock check, Build C. OD-003 pool exhaustion never occurred in use (0 allocation failures): covered by host tests, not an owner test
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067: fix ran in D, E, G, H with no new fault, but **released v1.20.1 (also the recovery firmware) still has the fault**; closing it is ChatGPT's decision · TWP-068 longest hold now 3.10 ms (synth patch load, in the prebuilt library) · IR-013 · TWP-013: ISSUE_REGISTER.md on `perf/phase0-1`
- 20–30 % CPU target: unverified, no saving claimed · Mutate DC does not read external wavetable files · raw E, G, H logs are attached in Jamie's ChatGPT "polyend tracker" chat, not in the repo · PT-001–034 register · `recovery/v1.20.1` tag missing
## Decided (all earlier restrictions stay in force: CLAUDE.md, docs/tasks/, PERFORMANCE_MASTER_PLAN.md, REVIEW_06–09)
- Provisionally accepted (ChatGPT): OD-001 to OD-005, OD-007 to OD-014, F01, `f6e931a` with SUB2 as built. Deferred: OD-006 Eco mode, FlexRAM changes, further speculative optimisation
- Jamie, 22–23 Dec: MIDI clock stays marked untested; no stable release until MIDI clock in and out are verified and the gates met, or he waives them after ChatGPT's review. Library banks that hold wavetable files use format version 2, with ChatGPT's safeguards; the project format does not change
- No sound change without Jamie's approval; no loss of quality, sample capacity or heap; stock 720 MHz clock; no further builds or merge to main without Jamie's approval
## Waiting on
- ChatGPT: final review of the `fc60c05` build, the stack result above all (+784 B, over Claude's own 6 KB limit, as `9254890` was); closure of TWP-067 and IR-013; acceptance of `fd914ed` · Jamie: Table 1 File and Table 2 File on the affected patch
## Next
1. Final review → Jamie's hardware session with the package he has downloaded (back up My Presets first; keep SUB2 sounding) → raw logs to ChatGPT. The approved build is used: **no further build or development, no merge to main**
