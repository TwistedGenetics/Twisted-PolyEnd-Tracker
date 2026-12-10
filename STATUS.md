# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/._
_First draft by Claude from the repo, 9 Dec 2026 — Jamie to check._

## Now
- Programme: **Performance Recovery** (engineering instruction 001) · working branch `perf/optimised-candidate`
- Baseline: `main` at `1dff845` (firmware v1.20.1). Nothing from the programme is merged to main yet.
- **Checkpoint:** `perf/optimised-candidate` at `3e2c65a` (code `6d190b0`, CI runs 48433292235 and 48433304188). Not packaged for the owner.
- Owner hardware: Build E (`d5fc1cb`) passed. Build F (`pkg/candidate-3`) reviewed, not authorised for owner testing.
- Plan: docs/engineering/PERFORMANCE_MASTER_PLAN.md · workstreams: WORKSTREAMS.md · decisions: OPTIMISATION_DECISIONS.md
- Restrictions, all in force: instruction 001 in PERFORMANCE_MASTER_PLAN.md; reviews 06–09 in REVIEW_06_PREFLIGHT.md, REVIEW_07/08/09_STATUS.md (branch `perf/phase0-1`); later instructions in docs/tasks/
## Implemented, awaiting review
- `6aa4c74` idle audio graph: reverb, delay, output limiters skip exactly-silent blocks (OD-001; ARM: 0 of 72 differ)
- `6d190b0` CRAFTY chorus, reverb, OTT a control block at a time (OD-002; ARM: 0 of 288 differ; −13.3% instructions vs v1.20.1)
- ITC after the reverb optimisation: 1,168 B free (release), 736 B (profiling + runner): MEMORY_BUDGET.md §1c
## Accepted (last 5)
- `5054a36` ARM validation results; JUNO chorus phase back to the original (DSP_VALIDATION.md §4)
- Build E (`d5fc1cb`): owner hardware testing passed
- Build D (`99e10b2`): initial stability test
- TWP-067 array-boundary fix (for consolidated testing); heap protection provisionally
- Build A (`7d78123`): first hardware validation passed (IR-013)
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067 synth-selection crashes: **not** classified resolved · TWP-068 interrupt holds · TWP-069 clock: ISSUE_REGISTER.md on `perf/phase0-1`
- IR-013 (branches `fix/ir-013-startup`, `audit/ir-013-*`): see ISSUE_REGISTER.md
## Outstanding (docs/tasks/perf-continuation-2026-12-09.md)
- Fast-memory placement and cache efficiency: not started. ITC is the binding limit; MEMORY_RECOVERY.md options A and C need measurements and owner approval
## Decided
- Optimisations must not change the sound without Jamie's approval (DSP_VALIDATION.md)
- No speed from lower quality: sample rate, interpolation and bit depth stay as they are
- Keep the stock 720 MHz clock (ChatGPT, 9 Dec) · Hold Build C until the stability assessment is complete
- No further owner testing yet: batch improvements into one consolidated candidate (ChatGPT, 9–10 Dec)
## Waiting on
- ChatGPT: review of `6aa4c74` and `6d190b0`
- Jamie + ChatGPT: Claude's proposal of one shared effects chain per CRAFTY track (est. ~15% of the audio budget with 6 voices; changes the sound; not started)
- Jamie: raw /TwistedPerf.txt and /TwistedCrash.txt from a hardware run (only summaries so far) · PT-001–034 register · `recovery/v1.20.1` tag
## Parked feature work (from before the performance programme)
- Song mode changes (TWISTED_SONG_MODE.md), synth ports (REESE, CRAFTY), see UPCOMING.md
## Next
1. <from ChatGPT's next instruction>
