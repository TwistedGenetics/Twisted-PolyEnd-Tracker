# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/._
_First draft by Claude from the repo, 9 Dec 2026 — Jamie to check._

## Now
- Programme: **Performance Recovery** (engineering instruction 001) · working branch `perf/optimised-candidate` · baseline `main` at `1dff845` (firmware v1.20.1); nothing from the programme is merged to main yet
- **Checkpoint:** production candidate `fd914ed` (OD-010 to OD-014, proposed; OPTIMISATION_DECISIONS.md "Final optimisation pass"). CI 48657454144 green (19 mandatory tests): production firmware `TrackerPlus_CE_fd914ed.ptf` (SHA-256 `09a984ee…bfe0050`) and, from the same run (`diag_too`), `TrackerPlus_DIAG_fd914ed.ptf`. ITC: production 127,816 B (3,248 B free; Build H 128,880), diagnostic 128,440 B (2,624 free; Build H 129,344), Mini 127,808 B; DTC +104 B; heap, OC, external RAM unchanged; local and CI agree. Not packaged, not cleared for flashing.
- Owner hardware: Build H (`pkg/candidate-5` `573a619`, source `2bf269f`), reverb decays and algorithms deliberately heavier than Build G: 198,006 blocks, 574.75 s, mean 60.3%, peak 93.8% (G 99.6%); interrupt hold max 2.37 ms; 0 faults, overruns, late callbacks, allocation failures, underruns; sequencer 399.6 µs in the slowest block, 494.3 µs in another window. Build G figures: docs/tasks/build-g-results-2026-12-10.md · Build F (`pkg/candidate-3`) reviewed, not authorised for owner testing.
- Plan: docs/engineering/PERFORMANCE_MASTER_PLAN.md · workstreams: WORKSTREAMS.md · decisions: OPTIMISATION_DECISIONS.md · restrictions, all in force: instruction 001 in PERFORMANCE_MASTER_PLAN.md; reviews 06–09 in REVIEW_06_PREFLIGHT.md, REVIEW_07/08/09_STATUS.md (branch `perf/phase0-1`); later instructions in docs/tasks/
## Implemented, awaiting review
- `fd914ed`: OD-010 sequencer clock (no per-block soft doubles; `test_seq_clock.cpp` 0 differ) · OD-011 55 small flash callees of ITC code into ITC (`itc_hot.ld`) · OD-012 1,890 B main-loop-only code out of ITC · OD-013 synth part gain powf once per change (`softclip_check.cpp` 0 differ) · OD-014 production candidate = ordinary build, workflow option `diag_too`. ARM vs `1dff845` 0 differ in every suite
- Verification of `89fbe46`: silent mark, relocation, state (OPTIMISATION_DECISIONS.md; `tools/perf/reloc_check.py`)
## Accepted (last 5)
- `37c50ce` OD-007 CRAFTY reverb silence path, OD-003 follow-up (mixer with an exhausted pool) · `2bf269f` OD-008 CRAFTY reverb and oscillators (bit-exact; bench estimates only), OD-009 slowest-block parts: provisionally accepted (ChatGPT, 10 Dec)
- `6aa4c74` OD-001 idle audio graph · `6d190b0` OD-002 CRAFTY block FX · `5146532` OD-003 idle voices · `e7b4553` OD-004 / `89fbe46` OD-005 ITC placement: provisionally accepted (10 Dec)
- `5054a36` ARM validation results; JUNO chorus phase back to the original (DSP_VALIDATION.md §4)
- Build H (`573a619`): initial hardware validation accepted, no repeat test (ChatGPT, 10 Dec) · Build G (`bf83d23`): initial diagnostic validation passed · Build E (`d5fc1cb`): owner hardware testing passed
- TWP-067 array-boundary fix (for consolidated testing); heap protection provisionally
## Open items (search the registers for these IDs; don't read them whole)
- TWP-067 synth-selection crashes: **not** classified resolved · TWP-068 interrupt holds (Build G 3.52 ms, Build H 2.37 ms) · TWP-069 clock: ISSUE_REGISTER.md on `perf/phase0-1` · IR-013 (branches `fix/ir-013-startup`, `audit/ir-013-*`): see ISSUE_REGISTER.md
## Outstanding (docs/tasks/perf-continuation-2026-12-09.md, perf-candidate-2026-12-10.md, build-g-results-2026-12-10.md, build-h-package-2026-12-10.md, build-h-review-2026-12-10.md)
- TASK 10 Dec, Build H review (build-h-review-2026-12-10.md): sequencer, DSP, memory, production candidate. Done: `fd914ed`, awaiting review. Not done: the sequencer's step-boundary event work (note-on/off into sample voices and synth parts, 400–494 µs) is not reduced: its flash code (sample note-on about 1.8 KB, `switchRowStep` 1,164 B) needs either a measured split (sample/synth note-on, rest; diagnostic build only) or more ITC. Preserve timing, groove, microtiming, MIDI and all sequencer functions; ARM bit-exact; worst case first; stop at diminishing returns; the 20–30% overall CPU target remains unverified
- Fast-memory placement: OD-004/005, OD-011/012 done; MEMORY_RECOVERY.md option A (one FlexRAM bank to ITC) can no longer come from the heap (do not reduce heap allocation): it would need about 24 KB of DTC static data moved out; options A and C need measurements and owner approval
- Hardware: measurement only when ChatGPT asks; no CPU saving claimed until hardware shows it · the Build H slowest block's other parts are in its raw TwistedPerf.txt · OD-003 block-exhaustion fix `37c50ce`: hardware confirmation pending (Builds G and H: 0 allocation failures) · CRAFTY stage profiling stays off for normal performance comparisons
## Decided
- Optimisations must not change the sound without Jamie's approval (DSP_VALIDATION.md); CRAFTY shared effects only as an optional Eco mode, the original the default (10 Dec)
- No speed from lower quality: sample rate, interpolation and bit depth stay as they are
- Keep the stock 720 MHz clock (ChatGPT, 9 Dec) · Hold Build C until the stability assessment is complete
- No further owner testing yet: batch improvements into one consolidated candidate (ChatGPT, 9–10 Dec); no further minor test builds (ChatGPT, 10 Dec); minimise owner testing, documentation and GitHub Actions use
- After Build G and for Build H (ChatGPT, 10 Dec): docs/tasks/build-g-results-2026-12-10.md and build-h-package-2026-12-10.md (worst case first; preserve audio quality, functionality, sample capacity; OD-003 follow-up, OD-007–009 provisionally accepted)
- After Build H (ChatGPT, 10 Dec): do not reduce sample capacity or heap allocation; production candidate without developer profiling, crash diagnostics and recovery kept, diagnostic build kept separately; CRAFTY Eco mode deferred pending owner approval; then resume feature development
## Waiting on
- ChatGPT: review of `fd914ed` (OD-010 to OD-014) and of the `89fbe46` verification; whether an owner package of `fd914ed` is wanted
- Jamie: OD-006 CRAFTY Eco mode (effects 38% of a voice; changes the sound; investigated, not implemented) · whether to pursue more ITC from DTC static data (heap untouched) · raw /TwistedPerf.txt and /TwistedCrash.txt from the Build G and H runs (only summaries so far) · PT-001–034 register · `recovery/v1.20.1` tag
## Parked feature work (from before the performance programme)
- Song mode changes (TWISTED_SONG_MODE.md), synth ports (REESE, CRAFTY), see UPCOMING.md
## Next
1. ChatGPT reviews `fd914ed`; if accepted and wanted, an owner package on a pkg/* branch from exactly that commit (production and diagnostic firmware, recovery firmware); then resume feature development
