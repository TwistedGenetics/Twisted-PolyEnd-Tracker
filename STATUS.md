# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/._
_First draft by Claude from the repo, 9 Dec 2026 — Jamie to check._

## Now
- Programme: **Performance Recovery** (engineering instruction 001) · working branch `perf/optimised-candidate` · baseline `main` at `1dff845` (firmware v1.20.1); nothing from the programme is merged to main yet
- **Checkpoint:** owner package of production candidate `fd914ed` (OD-010 to OD-014 provisionally accepted, ChatGPT 10 Dec): branch `pkg/production-fd914ed` (`767e8ff`, packaging only), CI 48672961216 green, artifact `owner-package-fd914ed…`. Production `TrackerPlus_CE_fd914ed.ptf` = the reviewed file (`09a984ee…bfe0050`, ITC 127,816 B), diagnostic `TrackerPlus_DIAG_fd914ed.ptf` (`3a39d7d4…bfe342d0`, ITC 128,440 B), recovery v1.20.1 (`3c44815d…dc32da`), MANIFEST.sha256, INSTRUCTIONS.html. Not yet cleared for flashing
- Owner hardware: Build H (`pkg/candidate-5` `573a619`, source `2bf269f`), reverb decays and algorithms deliberately heavier than Build G: 198,006 blocks, 574.75 s, mean 60.3%, peak 93.8% (G 99.6%); interrupt hold max 2.37 ms; 0 faults, overruns, late callbacks, allocation failures, underruns; sequencer 399.6 µs in the slowest block, 494.3 µs in another window. Build G figures: docs/tasks/build-g-results-2026-12-10.md · Build F (`pkg/candidate-3`) reviewed, not authorised for owner testing.
- Plan: docs/engineering/PERFORMANCE_MASTER_PLAN.md · workstreams: WORKSTREAMS.md · decisions: OPTIMISATION_DECISIONS.md · restrictions, all in force: instruction 001 in PERFORMANCE_MASTER_PLAN.md; reviews 06–09 in REVIEW_06_PREFLIGHT.md, REVIEW_07/08/09_STATUS.md (branch `perf/phase0-1`); later instructions in docs/tasks/
## Implemented, awaiting review
- Owner package `767e8ff` / CI 48672961216 (OPTIMISATION_DECISIONS.md, OD-014 "Owner package"): image checks on both builds (crash recorder, fault vectors, report; profiling absent in production, present in diagnostic; no runner); clock, memory map, heap, stack, `SAMPLE_MEMORY_SIZE` as v1.20.1. **Finding:** TWP-067 heap-damage recording is reached only from the profiler, so it is in the diagnostic build only
- Verification of `89fbe46`: silent mark, relocation, state (OPTIMISATION_DECISIONS.md; `tools/perf/reloc_check.py`)
## Accepted (last 5)
- `fd914ed` OD-010 to OD-014: provisionally accepted (ChatGPT, 10 Dec)
- `37c50ce` OD-007 CRAFTY reverb silence path, OD-003 follow-up (mixer with an exhausted pool) · `2bf269f` OD-008 CRAFTY reverb and oscillators (bit-exact; bench estimates only), OD-009 slowest-block parts: provisionally accepted (ChatGPT, 10 Dec)
- `6aa4c74` OD-001 idle audio graph · `6d190b0` OD-002 CRAFTY block FX · `5146532` OD-003 idle voices · `e7b4553` OD-004 / `89fbe46` OD-005 ITC placement: provisionally accepted (10 Dec)
- `5054a36` ARM validation results; JUNO chorus phase back to the original (DSP_VALIDATION.md §4)
- Build H (`573a619`): initial hardware validation accepted, no repeat test (ChatGPT, 10 Dec) · Build G (`bf83d23`): initial diagnostic validation passed · Build E (`d5fc1cb`): owner hardware testing passed
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067 synth-selection crashes: **not** classified resolved · TWP-068 interrupt holds (Build G 3.52 ms, Build H 2.37 ms) · TWP-069 clock: ISSUE_REGISTER.md on `perf/phase0-1` · IR-013 (branches `fix/ir-013-startup`, `audit/ir-013-*`): see ISSUE_REGISTER.md
## Outstanding (latest task: docs/tasks/final-owner-package-2026-12-11.md; earlier tasks in docs/tasks/)
- Final owner package (task of 11 Dec): built (`767e8ff`). Remaining: clearance for flashing, then Jamie's production validation (INSTRUCTIONS.html: sequencer clock/swing/MIDI clock, synth part volume, CRAFTY, reverb tails, large sample project, raw /TwistedCrash.txt). On success: conclude Performance Recovery, resume feature development. No merge to main without Jamie's approval
- Hardware: measurement only when ChatGPT asks; no CPU saving claimed until hardware shows it · the Build H slowest block's other parts are in its raw TwistedPerf.txt · OD-003 block-exhaustion fix `37c50ce`: hardware confirmation pending (Builds G and H: 0 allocation failures) · CRAFTY stage profiling stays off for normal performance comparisons
## Decided
- Optimisations must not change the sound without Jamie's approval (DSP_VALIDATION.md); CRAFTY shared effects only as an optional Eco mode, the original the default (10 Dec)
- No speed from lower quality: sample rate, interpolation and bit depth stay as they are
- Keep the stock 720 MHz clock (ChatGPT, 9 Dec) · Hold Build C until the stability assessment is complete
- No further owner testing yet: batch improvements into one consolidated candidate (ChatGPT, 9–10 Dec); no further minor test builds (ChatGPT, 10 Dec); minimise owner testing, documentation and GitHub Actions use
- After Build G and for Build H (ChatGPT, 10 Dec): docs/tasks/build-g-results-2026-12-10.md and build-h-package-2026-12-10.md (worst case first; preserve audio quality, functionality, sample capacity; OD-003 follow-up, OD-007–009 provisionally accepted)
- After Build H (ChatGPT, 10 Dec): do not reduce sample capacity or heap allocation; production candidate without developer profiling, crash diagnostics and recovery kept, diagnostic build kept separately; CRAFTY Eco mode deferred pending owner approval; then resume feature development
- Deferred (ChatGPT, 10 Dec): further speculative performance optimisation (incl. sequencer step-boundary work, build-h-review-2026-12-10.md), FlexRAM reallocation (MEMORY_RECOVERY.md options A/C), CRAFTY Eco mode (OD-006)
## Waiting on
- ChatGPT: review of the owner package (CI 48672961216) and the TWP-067 heap-watch finding; clearance for flashing
- Jamie: production validation on hardware; merge approval for main · raw /TwistedPerf.txt and /TwistedCrash.txt from the Build G and H runs (only summaries so far) · PT-001–034 register · `recovery/v1.20.1` tag
## Parked feature work (from before the performance programme)
- Song mode changes (TWISTED_SONG_MODE.md), synth ports (REESE, CRAFTY), see UPCOMING.md
## Next
1. ChatGPT clears the package → Jamie validates the production firmware → conclude Performance Recovery, merge to main only with Jamie's approval, resume feature development (parked list above)
