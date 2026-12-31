# Combined development instruction, 31 Dec 2026, 14:12
_The owner's text, unchanged. Section 2 is also in PROJECT_ARCHIVE_AND_RECOVERY.md, which is the one to work from._

# TWISTED TRACKER+ — COMBINED DEVELOPMENT INSTRUCTION

## 1. Current firmware and engineering review

ChatGPT has reviewed v1.24.0 candidate `8863259d` and provisionally approves continued development.

- Keep v1.23.0 build `29d76f2c` unchanged while Jamie completes hardware acceptance.
- Incorporate any confirmed v1.23.0 defects into v1.24.0.
- Complete integration of Milestones 10 and 11.
- The minor temporary backup folder recovery fault does not justify a separate v1.23.0 build.
- Continue all independent development without waiting for hardware results.
- Monitor internal RAM, external RAM, stack usage and real-time audio performance.
- Preserve all existing Twisted adaptations, particularly the approved live Akaizer.

## 2. Project Archive & Recovery
See PROJECT_ARCHIVE_AND_RECOVERY.md.

## 3. Continue Polyend plugin synthesiser development

Continue the isolated `.psyn` plugin host workstream.

The current prototype supports ACD, DIRT, FAT, PERC, VAP, WTFM and PHZ in emulation.

Continue:

- Plugin browsing and selection.
- Parameter editing.
- Preset loading and saving.
- Project recall.
- Exact plugin version management.
- Missing plugin handling.
- Plugin-specific dependency registration.
- Freeze and crash protection.
- Memory isolation.
- CPU and polyphony profiling.
- Safe memory allocation.
- Protection of existing Twisted synthesisers.
- Compatibility with the Project Archive & Recovery system.

Review the current timer-based freeze guard carefully. Do not represent it as a guaranteed audio deadline protection system while uncovered failure cases remain.

Plugin host production integration and hardware testing remain subject to the existing independent engineering review of its safety mechanism.

This does not prevent continued prototype development.

## 4. Continue creative development in parallel

Continue all previously approved workstreams, including:

- Break Lab.
- Automatic drum recognition.
- Individual slice stretching and processing.
- Drum layering.
- Jungle and Drum & Bass beat generation.
- Vintage sampling.
- Akaizer improvements to offline processing where required.
- Creative Sample Editor effects.
- Groove extraction and manipulation.
- Pattern Tools.
- Sequencer and Song Mode improvements.
- CRAFTY preset management and browsing.
- SUB2 improvements.
- Wavetable creation and management.
- Remaining Polyend CE firmware integrations.
- File Manager and library management.
- Performance optimisation.

Prioritise features that benefit Jungle, Drum & Bass, Speed Garage and UK Garage production.

## 5. Protect existing Twisted adaptations

Preserve the functionality and quality of existing Twisted developments.

Particularly protect:

- The approved live Sample Playback Akaizer.
- CRAFTY and its 2,048-preset library.
- CRAFTY Mutate.
- Custom wavetable support.
- SUB2 and its presets.
- NOTE shortcuts.
- Existing groove and sequencer functionality.
- Reverb improvements.
- Existing audio performance optimisations.
- Project and patch compatibility.

Refactoring is permitted where beneficial.

Report meaningful incompatibilities, reduced sound quality, memory loss or performance regressions as warnings with recommended solutions.

Do not introduce unnecessary restrictions that stunt development.

## 6. Continuous development policy

Do not stop the entire project because one workstream is awaiting hardware verification, an owner decision or an independent review.

Continue approved independent workstreams in parallel.

Carry out local builds, automated tests, regression checks and documentation continuously.

Maintain the authoritative development register and STATUS.md so that a new Claude session can immediately understand the entire roadmap and the current engineering position.

Clearly distinguish:

- Proposed.
- Approved.
- In development.
- Partially implemented.
- Implemented.
- Computer-tested.
- Hardware-verified.
- Released.

Do not represent emulation or automated computer testing as hardware verification.

## 7. Firmware packaging and acceptance

Jamie will complete the outstanding v1.23.0 hardware checklist separately.

Prepare v1.24.0 as a meaningful consolidated firmware update.

Avoid unnecessary intermediate firmware packages and repeated testing of functions that have already passed unless a genuine regression risk exists.

Paid GitHub builds, publication and merging into main retain separate owner approval.

Independent development must continue while these decisions are pending.

## 8. Next engineering report

Provide:

- Current branches and commits.
- Implemented roadmap IDs.
- Project Archive & Recovery progress.
- Plugin synthesiser progress.
- Remaining upstream Polyend integrations.
- Automated test results and known failures.
- Memory and performance measurements.
- Genuine engineering risks.
- Outstanding decisions.
- Overall roadmap completion percentage.
- Proposed contents of the next firmware milestone.

The objective is to complete the entire Twisted Tracker roadmap, not merely the current firmware version.

Continue development without unnecessary pauses.