# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/ and docs/tasks/._
_Updated 22 Dec 2026: fixes `9254890` written and host-tested, awaiting ChatGPT's code review._

## Now
- `main` `1dff845` = released v1.20.1; nothing from Performance Recovery or Phase 2 is merged. Phase 2: branch `feature/phase2-candidate`, firmware source `f92b542`, package `pkg/phase2-f92b542` `6581342`, CI 48974481782 green. `f92b542` contains all of `fd914ed`, which contains all of Build H's source `2bf269f`
- `f92b542` has been installed and tested by Jamie on his Tracker+ (production and diagnostic builds). Which of the two is on the unit now is not recorded. Before it, `fd914ed`: "all seems fine" (22 Dec)
- **Two failures:** CRAFTY Mutate percentage (TWP-070) and SUB2 factory presets (TWP-071). Fixed with TWP-072 in **`9254890`, `fix/phase2-ui`** (not built, not on hardware). Review: **docs/tasks/phase2-fixes-review-2026-12-22.md** (on `feature/phase2-candidate`)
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
| Phase 2, 22 Dec | `f92b542` | **2 FAILED** (above). Accepted: busy and light playback, swing, part volume, NOTE shortcuts, CRAFTY Library, existing SUB. Raw log checked: 16,570 blocks, mean 53.3%, peak 85.1%, 0 overruns, 0 late, 0 faults; hold 1.55 ms playing, 3.10 ms before playback |
- Never run: C (benchmark, on hold), F (not authorised). Clock measured at 720 MHz (B, D raw logs; E, G reported): TWP-069's measurement is done
## Outstanding hardware tests (after the fixes, one session)
1. The fixes: Mutate percentage, SUB2 preset list with save and reload, Save As popup
2. SUB2 CPU, and a synth patch loaded during playback, on the diagnostic build; raw /TwistedPerf.txt and /TwistedCrash.txt
3. Production build: saved CRAFTY preset recalled with the banks renamed away, clean power cycle
4. **MIDI clock in and out: not tested** (no MIDI equipment). Do not mark as passed
- Not needed again: Builds A–H, recovery flashing, clock check, Build C. OD-003 pool exhaustion never occurred in use (0 allocation failures): covered by host tests, not an owner test
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067: fix ran in D, E, G, H with no new fault, but **released v1.20.1 (also the recovery firmware) still has the fault**; closing it is ChatGPT's decision · TWP-068 longest hold now 3.10 ms (synth patch load, in the prebuilt library) · TWP-070, 071, 072 new · IR-013 · TWP-013: ISSUE_REGISTER.md on `perf/phase0-1`
- CRAFTY optional DC blocker deferred; Mutate DC does not read external wavetable files · raw E, G, H logs are attached in Jamie's ChatGPT "polyend tracker" chat, not in the repo · PT-001–034 register · `recovery/v1.20.1` tag missing
- 20–30 % CPU reduction target: unverified; no saving is claimed
## Decided (all earlier restrictions stay in force: CLAUDE.md, docs/tasks/, PERFORMANCE_MASTER_PLAN.md, REVIEW_06–09)
- Provisionally accepted (ChatGPT): OD-001 to OD-005, OD-007 to OD-014, F01, `f6e931a` with SUB2 as built. Deferred: OD-006 Eco mode, FlexRAM changes, further speculative optimisation
- No sound change without Jamie's approval; no loss of quality, sample capacity or heap; stock 720 MHz clock; no further builds or merge to main without Jamie's approval
## Waiting on
- ChatGPT: code review of `9254890`; whether the ARM and ITC checks may run in the CI build; closure of TWP-067 and IR-013 · Jamie: which SUB screen was clear, Load or Edit
## Next
1. Review passes → the single approved CI build → one owner package (`pkg/phase2-fixes-*`), MIDI clock marked untested → one hardware session. **No CI before the review; no merge to main; no stable release until MIDI clock in and out are verified (Jamie, 22 Dec)**
