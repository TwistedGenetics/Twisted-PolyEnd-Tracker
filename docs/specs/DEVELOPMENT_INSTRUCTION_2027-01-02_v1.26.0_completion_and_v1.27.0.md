# Twisted Tracker — v1.26.0 completion and v1.27.0 development

ChatGPT has independently reviewed `docs/tasks/review-package-2027-01-01b.md` and the relevant source code.

## 1. Engineering review outcome

Provisionally accepted:

- v1.26.0: `a60d7012` — 69/69 mandatory tests passed.
- Plugin diagnostic firmware: `b3a745b9` — 64/64 mandatory tests passed.
- Revised 64-slice saving and recovery implementation.
- Plugin memory protection and watchdog corrections.
- Dry bounce and master EQ export implementation.
- External RAM recovery.

Do not reopen previously accepted implementations without evidence of a genuine regression.

## 2. Finalise Freeze and Unfreeze

ChatGPT identified three remaining concerns in `tFreeze.cpp` and the associated PatternStore implementation.

### Original patch protection

Freeze currently replaces the original notes even when saving the original synthesiser patch fails.

Correct this behaviour:

- Preserve the original patch before replacing the notes.
- If patch preservation fails, retain the original notes and leave the rendered sample available.
- Preserve external wavetable dependencies and synth parameter settings.
- Ensure the original patch is included in portable project archives.

### Unfreeze protection

Unfreeze must not silently overwrite changes made after freezing.

- Detect conflicting edits.
- Provide a clear warning and appropriate recovery options.
- Preserve Undo.
- Where practical, allow restoration to another available track.
- Support restoration after saving, restarting and reopening the project.

### Frozen instrument identity

The current frozen instrument identification relies on sample length.

Replace this with a reliable identification mechanism that does not confuse different samples of identical length.

Verify instrument replacement, copying, renaming, project duplication, archive restoration and interrupted saves.

These are targeted corrections, not a request to redesign the entire Freeze system.

## 3. Finalise v1.26.0

Retain all implemented features:

- 64 sample slices.
- 64-slice Break Lab.
- Advanced conditional triggering.
- Eight performance scenes.
- Mixer and synth macro snapshots.
- Continuous synth preset morphing.
- Sidechain ducking.
- Song section and stem export.
- Envelope and filter visualisation.
- Variable-rate resampling.
- Synth Freeze and Unfreeze.
- Dry bounce without master processing.
- Master EQ included in exported audio.
- Memory optimisation.

Complete the targeted Freeze corrections, run the mandatory regression suite and prepare the final release candidate.

Do not expand the v1.26.0 scope unnecessarily.

Prepare one consolidated GitHub build for Jamie's approval, with a concise hardware checklist.

## 4. Plugin diagnostic firmware

The revised plugin diagnostic architecture is provisionally approved for diagnostic build preparation.

Prepare one separate GitHub diagnostic build from `diag/plugins`, commit `b3a745b9`, or its verified successor.

The build must remain separate from production firmware.

Hardware testing sequence:

1. Watchdog recovery without loading a plugin.
2. Memory protection and dedicated stack self-test.
3. Load and play one plugin.
4. Load and play multiple plugins.
5. Measure peak CPU usage and audio block deadlines.
6. Verify project saving, restarting and recall.
7. Verify missing-plugin and version-mismatch behaviour.
8. Confirm recovery from a deliberately stopped plugin under controlled diagnostic conditions.

Use Jamie's spare SD card and disposable test projects.

Request Jamie's explicit approval before triggering the diagnostic GitHub build.

Continue developing remaining Polyend plugin support independently, particularly OXIDE and engines requiring sample storage.

## 5. Begin v1.27.0 in parallel

Do not wait for v1.25.0 or v1.26.0 hardware acceptance before starting the next development phase.

### Workstream A — Multisample instruments

Investigate and implement practical multisample support:

- Key zones.
- Root notes.
- Velocity layers.
- Sample mapping.
- Independent pitch and tuning.
- Instrument saving and loading.
- Sample memory management.
- Portable instrument and project backups.
- Compatibility with existing sample instruments.

Prioritise a practical, hardware-friendly workflow rather than unnecessary complexity.

### Workstream B — Synthesiser workflow

Continue:

- Modulation matrix improvements.
- Editable graphical envelopes.
- Oscillator visualisation.
- Improved filter visualisation.
- Macro mapping.
- Preset categories, favourites and searching across all engines.
- Improved preset browsing with predictable encoder navigation.
- CRAFTY and SUB2 workflow refinements.

Preserve the existing Twisted synth engines, their identities and sounds.

### Workstream C — Mixing and effects

Develop:

- Live software master EQ if resource availability permits.
- Individual track EQ.
- Remaining dynamics processing.
- Creative effects.
- Mixer automation and performance controls.

Measure the cost of real-time processing. New effects must be bypassed by default so existing projects retain their sound.

### Workstream D — Break Lab and Jungle production

Prioritise the remaining creative roadmap features:

- Groove extraction and application.
- Groove manipulation.
- Kick and snare layering.
- Per-slice processing.
- Single-hit Akaizer.
- Advanced transient detection.
- Break rearrangement.
- Drum replacement.
- Vintage sampler processing.
- Creative resampling.
- Reusable break patterns.

Maintain synchronisation between breaks, slices, layers and pattern timing.

Preserve the established real-time Akaizer and Choppage sound.

### Workstream E — Project portability and recovery

Continue Project Archive and Recovery development, including:

- Incremental project backups.
- Batch project archiving without manually resaving every project.
- Portable sample and instrument dependencies.
- Wavetable and impulse response dependencies.
- Frozen instrument recovery data.
- Plugin versions and dependencies.
- Safe restoration and relinking.
- Verification of exported archives.

Jamie has approximately 600 GB of samples. Project backups must collect only the necessary dependencies rather than requiring the entire library to be duplicated.

### Workstream F — Polyend CE integration

Continue the remaining approved Polyend CE 1.1.1 integration items.

Audit upstream implementations against existing Twisted adaptations. Integrate beneficial improvements without replacing superior existing implementations.

Report unfinished, partially implemented and deferred upstream items individually.

## 6. Memory and performance

Current v1.26.0 figures:

- External RAM: approximately 41.6 KB free.
- ITC: 656 bytes free.
- DTC: 5,504 bytes free.
- OC: 2,392 bytes free.

Continue investigating:

- Safe relocation of non-critical code.
- Compact data structures.
- Shared temporary buffers with verified ownership.
- SD-based storage for appropriate assets.
- Efficient audio processing.
- DSP and memory allocation reuse.

Do not remove existing creative functionality simply to recover memory.

Protect sample capacity, audio quality, project compatibility and previous Twisted performance improvements.

Report resource constraints as engineering warnings with proposed solutions rather than automatically stopping development.

## 7. Reduce repeated hardware testing

Jamie should only need to test new or materially changed functions.

- Preserve all previous accepted test results.
- Consolidate hardware acceptance into meaningful firmware milestones.
- Avoid repeated testing of CRAFTY, SUB2 and unrelated functionality.
- Where practical, combine outstanding v1.25.0 and v1.26.0 checks into one installation and acceptance session, without losing necessary regression coverage.
- Keep plugin diagnostics separate because of their experimental nature.

## 8. Development roadmap

Maintain all 238 registered roadmap items.

Current recorded position:

- Released: 102.
- Hardware verified: 17.
- Computer tested: 52.
- Partially implemented: 14.
- In development: 6.
- Proposed: 39.
- Deferred: 1.
- Rejected: 7.

Combined progress: approximately 71.8%.

The objective remains completion of the entire agreed roadmap.

## 9. Development authority

Continue routine implementation, investigation, refactoring and computer testing independently, in parallel where practical.

Do not repeatedly stop for minor engineering decisions.

Only escalate genuine owner decisions, significant resource trade-offs or compatibility risks.

Paid GitHub builds, publication and merging into `main` remain subject to Jamie's explicit approval.

## 10. Next checkpoint

Provide:

- Final v1.26.0 candidate and regression results.
- Plugin diagnostic build readiness.
- Exact branches and commit hashes.
- v1.27.0 development progress.
- Updated roadmap statistics.
- Memory, stack and processor measurements.
- Outstanding limitations.
- Consolidated hardware acceptance checklist.
- Necessary owner decisions only.

**Proceed immediately. Finish v1.26.0, progress plugin diagnostics and continue building v1.27.0 in parallel. Maintain momentum until the agreed roadmap is completed.**