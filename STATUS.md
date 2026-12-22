# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/ and docs/tasks/._
_Reconciled 22 Dec 2026 from git, docs/engineering, Jamie's ChatGPT log submissions, the raw logs on his Mac and a photo of the unit. Awaiting ChatGPT's review._

## Now
- `main` `1dff845` = released v1.20.1; nothing from Performance Recovery or Phase 2 is merged. Phase 2: branch `feature/phase2-candidate`, firmware source `f92b542`, package `pkg/phase2-f92b542` `6581342`, CI 48974481782 green. `f92b542` contains all of `fd914ed`, which contains all of Build H's source `2bf269f`
- **On the unit now: `fd914ed`** (Config → Firmware photo, 22 Dec: 1.20.1 CE, build fd914ed). It starts and runs its menus. The screen alone does not say production or diagnostic. Jamie, 22 Dec, asked whether it has worked normally: "all seems fine". No logs (none were asked for)
- **`f92b542`: no hardware test found.** Package downloaded to Jamie's Mac 22 Dec 21:12, all 18 files match MANIFEST.sha256. ChatGPT (22 Dec): provisionally accepted for hardware testing in place of a separate `fd914ed` test; not a release approval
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
| Phase 2 | `f92b542` | NOT TESTED |
- Never run: C (benchmark, on hold), F (not authorised). Clock measured at 720 MHz (B, D raw logs; E, G reported): TWP-069's measurement is done
## Outstanding hardware tests (only what changed after Build H; one session on `f92b542`)
1. `fd914ed` changes (OD-010 to OD-014): sequencer timing with swing, MIDI clock in and out, synth part volume. Jamie reports `fd914ed` fine in normal use but did not say whether these were used; ChatGPT decides whether his report closes them. **The `f92b542` instructions do not list MIDI clock, swing or part volume: add them to the session if they stay open**
2. Phase 2 on the diagnostic build: NOTE shortcuts, CRAFTY Library, Mutate (0 % and exact Revert), SUB2, old SUB project unchanged; interrupt hold while patches load; CPU with SUB2; raw /TwistedPerf.txt and /TwistedCrash.txt
3. Production build of `f92b542`: starts, saved CRAFTY preset recalled with the banks renamed away, clean power cycle, /TwistedCrash.txt
- Not needed again: Builds A–H, recovery flashing, clock check, Build C. OD-003 pool exhaustion never occurred in use (0 allocation failures): covered by host tests, not an owner test
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067: fix ran in D, E, G, H with no new fault, but **released v1.20.1 (also the recovery firmware) still has the fault**; closing it is ChatGPT's decision · TWP-068 longest hold 2.37 ms (H) · IR-013 · TWP-013: ISSUE_REGISTER.md on `perf/phase0-1`
- CRAFTY optional DC blocker deferred · raw E, G, H logs are attached in Jamie's ChatGPT "polyend tracker" chat, not in the repo · PT-001–034 register · `recovery/v1.20.1` tag missing
- 20–30 % CPU reduction target: unverified; no saving is claimed
## Decided (all earlier restrictions stay in force: CLAUDE.md, docs/tasks/, PERFORMANCE_MASTER_PLAN.md, REVIEW_06–09)
- Provisionally accepted (ChatGPT): OD-001 to OD-005, OD-007 to OD-014, F01, `f6e931a` with SUB2 as built. Deferred: OD-006 Eco mode, FlexRAM changes, further speculative optimisation
- No sound change without Jamie's approval; no loss of quality, sample capacity or heap; stock 720 MHz clock; no further builds or merge to main without Jamie's approval
## Waiting on
- ChatGPT: review of this reconciliation; acceptance of `fd914ed` on Jamie's report; whether swing, MIDI clock and part volume stay on the `f92b542` list · Jamie: nothing until then
## Next
1. ChatGPT reviews → one `f92b542` session covering the list above → results reviewed → Jamie decides on release and main. Fixes-only plan: planning only, after the results
