# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. Updated by /wrap; the detail lives in docs/engineering/._
_First draft by Claude from the repo, 9 Dec 2026 — Jamie to check._

## Now
- Programme: **Performance Recovery** (engineering instruction 001) · working branch `perf/optimised-candidate`
- Baseline: `main` at `1dff845` (firmware v1.20.1). Nothing from the programme is merged to main yet.
- Latest push (9 Dec): engines checked on the firmware's own compiler; JUNO's chorus phase back to the original
- Owner package: `pkg/candidate-3` (third consolidated candidate, Build F), 9 Dec
- Plan: docs/engineering/PERFORMANCE_MASTER_PLAN.md · workstreams P1–P6: docs/engineering/WORKSTREAMS.md

## Open items (search the registers for these IDs; don't read them whole)
- IR-013 (branches `fix/ir-013-startup`, `audit/ir-013-*`): see ISSUE_REGISTER.md
- TWP-067 heap (branch `fix/twp-067-heap`): see ISSUE_REGISTER.md
- Latest independent review: review 03 in INDEPENDENT_REVIEW.md

## Decided
- Optimisations must not change the sound without Jamie's approval (DSP_VALIDATION.md)
- No speed from lower quality: sample rate, interpolation and bit depth stay as they are

## Waiting on
- Jamie: hardware testing of Build F (`pkg/candidate-3`)
- ChatGPT: review of the latest candidate

## Parked feature work (from before the performance programme)
- Song mode changes (TWISTED_SONG_MODE.md), synth ports (REESE, CRAFTY), see UPCOMING.md

## Next
1. <from ChatGPT's next instruction>
