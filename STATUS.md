# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/._
_First draft by Claude from the repo, 9 Dec 2026 — Jamie to check._

## Now
- Programme: **Performance Recovery** (engineering instruction 001) · working branch `perf/optimised-candidate`
- Baseline: `main` at `1dff845` (firmware v1.20.1). Nothing from the programme is merged to main yet.
- **Checkpoint:** `perf/optimised-candidate` at `21a1e75` (code `89fbe46`, CI runs 48444498606 and 48444509263, ARM 0 of 774 differ). The consolidated candidate; not packaged for the owner.
- Owner hardware: Build E (`d5fc1cb`) passed. Build F (`pkg/candidate-3`) reviewed, not authorised for owner testing.
- Plan: docs/engineering/PERFORMANCE_MASTER_PLAN.md · workstreams: WORKSTREAMS.md · decisions: OPTIMISATION_DECISIONS.md
- Restrictions, all in force: instruction 001 in PERFORMANCE_MASTER_PLAN.md; reviews 06–09 in REVIEW_06_PREFLIGHT.md, REVIEW_07/08/09_STATUS.md (branch `perf/phase0-1`); later instructions in docs/tasks/
## Implemented, awaiting review
- `5146532` idle sample voices skip work that cannot change a zero block (OD-003; voice bench 0 of 54 differ)
- `e7b4553` cold library code out of ITC (OD-004, −11,552 B) · `89fbe46` per-block flash code into ITC (OD-005, +6,976 B) · ITC free 5,368 B release, 4,928 B profiling (was 1,168 / 736)
## Accepted (last 5)
- `6aa4c74` OD-001 idle audio graph · `6d190b0` OD-002 CRAFTY block FX: provisionally accepted (10 Dec)
- `5054a36` ARM validation results; JUNO chorus phase back to the original (DSP_VALIDATION.md §4)
- Build E (`d5fc1cb`): owner hardware testing passed
- TWP-067 array-boundary fix (for consolidated testing); heap protection provisionally
- Build D (`99e10b2`): initial stability test · Build A (`7d78123`): first hardware validation passed (IR-013)
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067 synth-selection crashes: **not** classified resolved · TWP-068 interrupt holds · TWP-069 clock: ISSUE_REGISTER.md on `perf/phase0-1`
- IR-013 (branches `fix/ir-013-startup`, `audit/ir-013-*`): see ISSUE_REGISTER.md
## Outstanding (docs/tasks/perf-continuation-2026-12-09.md)
- Fast-memory placement and cache efficiency: OD-004/005 done; MEMORY_RECOVERY.md options A and C still need measurements and owner approval
- TASK 10 Dec (docs/tasks/perf-candidate-2026-12-10.md): hardware measurement of the candidate when ChatGPT asks; no CPU saving claimed until then · unresolved: OD-003 block-exhaustion edge case; CRAFTY reverb bit-exact idle skip (OD-006) not measured
## Decided
- Optimisations must not change the sound without Jamie's approval (DSP_VALIDATION.md); CRAFTY shared effects only as an optional Eco mode, the original the default (10 Dec)
- No speed from lower quality: sample rate, interpolation and bit depth stay as they are
- Keep the stock 720 MHz clock (ChatGPT, 9 Dec) · Hold Build C until the stability assessment is complete
- No further owner testing yet: batch improvements into one consolidated candidate (ChatGPT, 9–10 Dec)
## Waiting on
- ChatGPT: review of OD-003 to OD-005 (`5146532`, `e7b4553`, `89fbe46`)
- Jamie: OD-006 CRAFTY Eco mode (effects 38% of a voice; changes the sound; investigated, not implemented)
- Jamie: raw /TwistedPerf.txt and /TwistedCrash.txt from a hardware run (only summaries so far) · PT-001–034 register · `recovery/v1.20.1` tag
## Parked feature work (from before the performance programme)
- Song mode changes (TWISTED_SONG_MODE.md), synth ports (REESE, CRAFTY), see UPCOMING.md
## Next
1. <from ChatGPT's next instruction>
