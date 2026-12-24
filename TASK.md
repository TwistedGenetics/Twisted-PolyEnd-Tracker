# Twisted Tracker — Phase 2 Final Engineering Decisions and TG-111 Planning

## 1. Owner decisions — 24 December 2026

Jamie has explicitly approved:

- Waiving MIDI clock input/output hardware testing for this release. Record both as **untested**, not passed.
- TG-111 three-row wavetable browser design.
- Stopping wavetable selection at folder boundaries.
- SHIFT + jog wheel moving ten wavetables at a time.
- TG-111 detailed development planning only.

## 2. ChatGPT independent engineering rulings

- `fd914ed`: accepted.
- Performance Recovery programme: close for the accepted scope. Do not claim unverified benchmark improvements.
- `fc60c05`: accepted as the Phase 2 release candidate.
- TWP-067 and IR-013: close for the candidate. Retain documentation of the known fault in the older recovery firmware.
- Stack capacity: accepted for this candidate as a documented exception to the static stack limit. Do not globally relax that limit.
- Missing wavetable file test: host evidence accepted; hardware test not performed.
- TWP-072 and TWP-073: host evidence accepted.
- TWP-077: streamed-sample hardware acceptance passed. Retain the underlying SD-service delay risk.
- TWP-078: confirmed pre-existing wavetable scanning defect. Plan a separate correction with TG-111.
- TWP-076: no gain changes authorised.
- TG-152: remains a proposed enhancement.
- Previously accepted hardware tests do not need repeating.

Record individual tests accurately, including any checks not explicitly performed on hardware.

## 3. Correct diagnostic statistics

Correct the playback accounting in STATUS.md and the hardware acceptance report.

Second `fc60c05` diagnostic session:

- Total audio blocks: 250,960.
- Sequencer playback blocks: 79,062.
- Sequencer playback duration: 229.475 seconds.
- Weighted playback CPU: 24.4%.
- Peak playback CPU: 79.5%.

Combined `fc60c05` sessions:

- Sequencer playback blocks: 462,783.
- Sequencer playback duration: approximately 22.4 minutes.
- Weighted mean playback CPU: approximately 22.3%.
- Peak playback CPU: 79.5%.
- Zero recorded deadline overruns, streaming underruns or allocation failures.

Do not confuse total audio processing time with sequencer playback time.

## 4. Stable release preparation

Prepare a final release plan covering:

- Controlled integration of the tested `fc60c05` source.
- Proposed firmware version.
- Source equivalence verification.
- Production firmware packaging.
- Release notes and documented limitations.
- SD card backup instructions.
- Version 2 CRAFTY preset bank compatibility and downgrade implications.
- Firmware recovery instructions and verified recovery image.
- Minimum final production-image verification.

Explicitly document MIDI clock as untested and waived by Jamie for this release.

## 5. TG-111 — approved interface design

For both CRAFTY wavetable oscillators, use three rows:

| Parameter | Example |
|---|---|
| Table 1 Folder | Virus TI2 |
| Table 1 File | Growl 07 |
| Table 1 Status | 12/128 Loaded |
| Table 2 Folder | Bass Tables |
| Table 2 File | Dark Bass 16 |
| Table 2 Status | 16/64 Loaded |

### Navigation

- Folder row selects the folder independently.
- File row selects wavetables within that folder.
- Stop at folder boundaries.
- SHIFT + jog wheel advances ten files at a time.
- Show filenames independently from their folder paths.
- Preserve readable filenames, including distinguishing characters at the end.
- Display loading, loaded, scanning, missing and relevant file-error states.

### Engineering requirements

- Correct TWP-078 so a background rescan does not temporarily invalidate existing wavetable selections.
- Investigate large folder performance and long paths.
- Investigate bounded directory scanning, ensuring shared filesystem access remains safe.
- Avoid blocking streamed-sample servicing.
- Preserve stable wavetable IDs and existing saved references.
- Maintain compatibility with existing projects, patches and preset banks.
- Do not increase audio interrupt processing.
- Do not reduce sample capacity or existing memory reserves without explicit approval.
- Establish actual memory, CPU and SD latency budgets rather than relying on estimates.
- Preserve existing DSP behaviour and sound quality.

Provide implementation stages, risks, regression tests, hardware acceptance criteria and estimated development effort.

Keep TG-111 separate from the Phase 2 stable release.

## 6. Governance and next checkpoint

Update the relevant engineering records and prepare the release-readiness and TG-111 planning packages for ChatGPT's independent review.

**This is not authorisation to implement TG-111, trigger CI, create a firmware build, merge branches or publish a release.**

Stop after documentation and planning. Report precisely what remains for Jamie to approve.
