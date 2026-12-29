# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/ and docs/tasks/._
_Updated 29 Dec 2026. **Programme: docs/DEVELOPMENT_REGISTER.md (all 208 roadmap IDs; search it), roadmap text docs/MASTER_DEVELOPMENT_ROADMAP.md. Now: Milestone 1 ready for review, docs/tasks/milestone-1.md, branch `feature/milestone-1`; work goes on in `feature/milestone-2`; decisions D5 to D7 in docs/tasks/ce-1.1-assessment.md.** v1.21.0 is built and checked, not published: docs/tasks/phase2-release-build-v1.21.0.md; test record: docs/tasks/phase2-fc60c05-hardware-2026-12-23.md._

## Now
- `main` `1dff845` = released v1.20.1; nothing from Performance Recovery or Phase 2 is merged. Phase 2: branch `feature/phase2-candidate`, firmware source `f92b542`, package `pkg/phase2-f92b542` `6581342`, CI 48974481782 green. `f92b542` contains all of `fd914ed`, which contains all of Build H's source `2bf269f`. The fixes (`fix/phase2-ui`, then `fix/phase2-crafty` on top) are **not yet merged into it**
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
| Production candidate | `fd914ed` | Accepted (ChatGPT, 24 Dec); owner reports normal use fine |
| Phase 2, 22 Dec | `f92b542` | **2 FAILED:** Mutate percentage (TWP-070), SUB2 presets (TWP-071). Accepted: busy and light playback, swing, part volume, NOTE shortcuts, CRAFTY Library, existing SUB. Raw log checked: 16,570 blocks, mean 53.3%, peak 85.1%, 0 overruns, 0 late, 0 faults; hold 1.55 ms playing, 3.10 ms before playback |
| Phase 2 fixes, 23 Dec | `9254890` | **PASSED for the tested workload** (raw log checked): 188,223 blocks, mean 27.9%, peak 49.1%, 0 overruns, 0 late, 0 faults; hold 1.71 ms before playback. SUB2 loaded but almost silent (0.6 µs a block). Package and hashes: docs/tasks/phase2-fixes-review-2026-12-22.md |
| CRAFTY corrections, 23 Dec | `fc60c05` | **PASSED for the tested workload** (raw log checked: 101 records, checksums valid): 383,721 blocks, mean 21.8%, peak 70.4%, 0 overruns, 0 late, 0 allocation failures, 0 underruns; stack 9,549 of 20,480 B; SUB2 sounding; hold 2.78 ms playing |
| Second session, 24 Dec | `fc60c05` | **PASSED** (as reported by ChatGPT; logs not seen by Claude): 79,062 playback blocks (229.5 s) of 250,960 in all; playback mean 24.4%, peak 79.5%; one 84.7% outside playback; stack 9,389 B; SD gaps about 800 ms. **Both sessions:** 462,783 playback blocks (22.4 min), mean 22.3%, peak 79.5%, 0 overruns, underruns or allocation failures |
- Never run: C (benchmark, on hold), F (not authorised). Clock measured at 720 MHz (B, D raw logs; E, G reported): TWP-069's measurement is done · Not needed again: Builds A–H, recovery flashing, clock check, Build C. OD-003 pool exhaustion never occurred in use (0 allocation failures): covered by host tests, not an owner test
## Position after the `fc60c05` session
- **Passed:** long streamed sample, SUB2 and CRAFTY wavetable presets saved and reloaded, TI2 wavetables, wavetable recall after restart, slot aimed at its own source (TWP-075), production image runs normally, Save As and Random Save As (Random presets appear in Library → My Presets), SUB2 sounding in sustained playback, Pattern Editor NOTE shortcuts; before that, on `9254890`: TWP-070, TWP-071, Library browsing, swing, part volume, existing SUB
- **`fc60c05`** (`fix/phase2-crafty`): TWP-073, 074 (bank version 2), 075. Package `pkg/phase2-crafty-fc60c05` `958ae0f`, CI **51398627006**, production SHA-256 `aa91005e…`, diagnostic `bf23e576…`. Limits and downgrade steps: docs/tasks/phase2-crafty-review-2026-12-23.md
- **MIDI clock in and out: UNTESTED, waived by Jamie for this release (24 Dec).** Accepted on computer tests only: missing wavetable file, TWP-072, TWP-073 label. Not named in any ruling: stepping wavetable presets while playing, "Edit > Save As keeps all"
- **Concerns kept open:** TWP-077 main-loop stalls up to 1,042 ms against 371 ms held by a streamed sample (acceptance passed) · TWP-078 files look missing during a re-scan · TWP-079 (new) a damaged wavetable index can swap wavetables in projects; both also in v1.20.1, planned with TG-111 · TWP-076 no gain change
- **TG-111** design approved, build not authorised: docs/tasks/tg-111-development-plan.md · **TG-152** proposed only · **Deferred:** TWP-068 long holds (closed library); CRAFTY DC blocker; OD-006; FlexRAM
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067 and IR-013: closed for the candidate; **released v1.20.1 (also the recovery firmware) still has the TWP-067 fault** · TWP-068 longest hold 3.10 ms stopped, 2.78 ms in playback (synth patch load, in the prebuilt library; 0 late) · TWP-013: ISSUE_REGISTER.md on `perf/phase0-1`
- 20–30 % CPU target: unverified, no saving claimed · Mutate DC does not read external wavetable files · raw E, G, H logs are attached in Jamie's ChatGPT "polyend tracker" chat, not in the repo · PT-001–034 register · `recovery/v1.20.1` tag: refused to Claude by GitHub; the branch `recovery-files/v1.20.1` `2258276` holds checked copies instead
## Decided (all earlier restrictions stay in force: CLAUDE.md, docs/tasks/, PERFORMANCE_MASTER_PLAN.md, REVIEW_06–09)
- Provisionally accepted (ChatGPT): OD-001 to OD-005, OD-007 to OD-014, F01, `f6e931a` with SUB2 as built. Deferred: OD-006 Eco mode, FlexRAM changes, further speculative optimisation
- Stack: 7,272 B chain accepted for `fc60c05` only; the 6,144 B limit stays. Performance Recovery closed for its accepted scope, no benchmark claims. Library banks that hold wavetable files use format version 2, with ChatGPT's safeguards; the project format does not change
- No sound change without Jamie's approval; no loss of quality, sample capacity or heap; stock 720 MHz clock; no further builds or merge to main without Jamie's approval
## Waiting on, and next
- **`main` still has the old publishing workflow until `release/1.21.0` is on it: until then, push nothing else to `main`, and never push a `v*` tag onto an older commit** (TWP-016)
- **v1.21.0 built once from `ca2a076`, run 51785418784, firmware `094d6fb1…`; its 4 outstanding checks passed in check-only run 51790093017.** Publishing exception for that one build: `release/1.21.0` `5a2c6ed`, never run. Next: ChatGPT's final review and Jamie's 8-step check (docs/tasks/phase2-release-build-v1.21.0.md), then his approval to move `main` and publish. **Merge, tag, release and GitHub builds need Jamie's approval. Development on feature branches with local builds is authorised (29 Dec)**; TG items marked Proposed are not. D1 to D4 approved 29 Dec; open: D5 to D7; TWP-080 to 082 (fixed on `feature/milestone-1`, 081 in part)
