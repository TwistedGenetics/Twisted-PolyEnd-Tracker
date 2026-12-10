# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/._
_First draft by Claude from the repo, 9 Dec 2026 — Jamie to check._

## Now
- Programme: **Performance Recovery** (engineering instruction 001) · working branch `perf/optimised-candidate` · baseline `main` at `1dff845` (firmware v1.20.1); nothing from the programme is merged to main yet
- **Checkpoint:** Build H owner package, `pkg/candidate-5` `573a619` (firmware source `2bf269f`, one packaging commit); CI 48625291152 green (18 mandatory tests), artifact `start-check-package-build-H`; `TrackerPlus_DIAG_573a619.ptf` SHA-256 `b8b1a565…2795a0`; recovery v1.20.1 hash verified. Diagnostic as Build G: profiler and OD-009 on, benchmark runner off, CRAFTY stage timing off (the script refuses it). ITC 129,344 B (1,720 B free; Build G 126,136 B, +3,208 B; local and CI agree); release `2bf269f` 128,880 B (2,184 B free). Not cleared for flashing.
- Owner hardware: Build G (`pkg/candidate-4` `bf83d23`, source `89fbe46`): mean 55% (Build E 61%; workloads not identical), peak 99.6%, 167 blocks over 80%; 0 faults, overruns, late callbacks, allocation failures, underruns; interrupt hold max 3.52 ms; free heap min 61,560 B. Build F (`pkg/candidate-3`) reviewed, not authorised for owner testing.
- Plan: docs/engineering/PERFORMANCE_MASTER_PLAN.md · workstreams: WORKSTREAMS.md · decisions: OPTIMISATION_DECISIONS.md · restrictions, all in force: instruction 001 in PERFORMANCE_MASTER_PLAN.md; reviews 06–09 in REVIEW_06_PREFLIGHT.md, REVIEW_07/08/09_STATUS.md (branch `perf/phase0-1`); later instructions in docs/tasks/
## Implemented, awaiting review
- Build H package `573a619`: Build G's packaging for `2bf269f`; owner check ~25 min (CRAFTY, reverb endings, CPU figures from the same projects as Build G; asks for the raw TwistedPerf.txt and TwistedCrash.txt)
- Verification of `89fbe46`: silent mark, relocation, state (OPTIMISATION_DECISIONS.md; `tools/perf/reloc_check.py`)
## Accepted (last 5)
- `37c50ce` OD-007 CRAFTY reverb silence path, OD-003 follow-up (mixer with an exhausted pool) · `2bf269f` OD-008 CRAFTY reverb and oscillators (bit-exact; bench estimates only), OD-009 slowest-block parts: provisionally accepted (ChatGPT, 10 Dec)
- `6aa4c74` OD-001 idle audio graph · `6d190b0` OD-002 CRAFTY block FX · `5146532` OD-003 idle voices · `e7b4553` OD-004 / `89fbe46` OD-005 ITC placement: provisionally accepted (10 Dec)
- `5054a36` ARM validation results; JUNO chorus phase back to the original (DSP_VALIDATION.md §4)
- Build G (`bf83d23`): initial diagnostic validation passed (ChatGPT, 10 Dec) · Build E (`d5fc1cb`): owner hardware testing passed
- TWP-067 array-boundary fix (for consolidated testing); heap protection provisionally
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067 synth-selection crashes: **not** classified resolved · TWP-068 interrupt holds (Build G: max 3.52 ms) · TWP-069 clock: ISSUE_REGISTER.md on `perf/phase0-1` · IR-013 (branches `fix/ir-013-startup`, `audit/ir-013-*`): see ISSUE_REGISTER.md
## Outstanding (docs/tasks/perf-continuation-2026-12-09.md)
- Fast-memory placement and cache efficiency: OD-004/005 done; MEMORY_RECOVERY.md options A and C still need measurements and owner approval
- TASK 10 Dec (docs/tasks/perf-candidate-2026-12-10.md): hardware measurement of the candidate when ChatGPT asks; no CPU saving claimed until then (Build G measured: see Now; Build H packaged for it) · OD-003 block-exhaustion edge case: fix `37c50ce` provisionally accepted, hardware confirmation pending (Build G: 0 allocation failures) · CRAFTY reverb bit-exact idle skip: OD-007, provisionally accepted
- TASK 10 Dec, Build G results (docs/tasks/build-g-results-2026-12-10.md): further peak CPU reduction, worst case first: OD-008 done; the 99.6% peak is not yet traced to a part (OD-009 in Build H's run, or raw /TwistedPerf.txt `engines:` lines from Build G)
- TASK 10 Dec, Build H (docs/tasks/build-h-package-2026-12-10.md): package done, awaiting review · CRAFTY stage profiling stays off for normal performance comparisons · preserve the original sound, functionality, sample capacity and processor clock · minimise owner testing, documentation and GitHub Actions use
## Decided
- Optimisations must not change the sound without Jamie's approval (DSP_VALIDATION.md); CRAFTY shared effects only as an optional Eco mode, the original the default (10 Dec)
- No speed from lower quality: sample rate, interpolation and bit depth stay as they are
- Keep the stock 720 MHz clock (ChatGPT, 9 Dec) · Hold Build C until the stability assessment is complete
- No further owner testing yet: batch improvements into one consolidated candidate (ChatGPT, 9–10 Dec); no further minor test builds (ChatGPT, 10 Dec)
- After Build G (ChatGPT, 10 Dec): proceed with the mixer exhaustion correction, OD-007 and further peak CPU reduction, worst case first; preserve audio quality, functionality and sample capacity; consolidate; no further incremental owner testing or unnecessary documentation
- Build H (ChatGPT, 10 Dec): OD-003 follow-up, OD-007, OD-008, OD-009 provisionally accepted; one owner package with all accepted optimisations, peak-block diagnostic monitoring and recovery firmware
## Waiting on
- ChatGPT: review of the Build H package `573a619` and clearance for flashing · review of the `89fbe46` verification
- Jamie: OD-006 CRAFTY Eco mode (effects 38% of a voice; changes the sound; investigated, not implemented) · raw /TwistedPerf.txt and /TwistedCrash.txt from the Build G run (asked 10 Dec; only summaries so far) · PT-001–034 register · `recovery/v1.20.1` tag
## Parked feature work (from before the performance programme)
- Song mode changes (TWISTED_SONG_MODE.md), synth ports (REESE, CRAFTY), see UPCOMING.md
## Next
1. ChatGPT reviews `573a619`; if cleared, Jamie runs Build H's check (INSTRUCTIONS.html in the package, ~25 min) and sends the raw files; then compare with Build G project by project and trace the peak from `audio_slowest_block_us`
