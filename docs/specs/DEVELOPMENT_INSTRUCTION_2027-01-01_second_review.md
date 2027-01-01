# Twisted Tracker — Independent engineering review and next development phase

ChatGPT has reviewed `docs/tasks/review-package-2027-01-01.md`, the relevant source code and the current development register.

## 1. Engineering acceptance

Provisionally approved for continued development:

- v1.26.0: `feature/v1.26.0`, commit `196877f6` — 67/67 mandatory tests passed.
- 64 slices: `feature/slices-64`, commit `2f66956f`, integrated into v1.26.0.
- Plugin diagnostic firmware: `diag/plugins`, commit `0fa3f3e4` — 64/64 mandatory tests passed and seven plugins tested successfully in emulation.

v1.25.0 remains approved for hardware acceptance. Jamie will complete those tests separately.

Do not rebuild v1.25.0 unless a genuine defect is identified. Do not pause other development while awaiting hardware results.

## 2. Complete the remaining 64-slice reliability corrections

ChatGPT identified a remaining concern in `core/FileManager/MoreSlices.cpp`.

In `toProject()`, the result of reading the workspace companion file is not always acted upon. An unreadable or damaged companion file must not result in a successful but incomplete project save.

Address the following:

- Propagate companion file read and write failures appropriately.
- Preserve previously valid slice information.
- Prevent stale companion data from being applied to replacement instruments, including instruments with identical sample lengths and first 48 markers.
- Preserve recoverable data during interrupted saves.
- Check project saving, instrument export, Collect All, ZIP archives and restoration.
- Add targeted regression tests for these specific scenarios.

This is a focused correction. Continue unrelated development in parallel.

## 3. Plugin synthesiser diagnostic firmware

The revised diagnostic memory-protection approach is provisionally accepted.

Before preparing the diagnostic build:

- Ensure hardware builds cannot execute plugins without valid memory protection, dedicated stacks and a functioning watchdog.
- Review the fallback paths in `PluginGuard.cpp` and `PsynEngine.cpp`, including the nullable fence and watchdog functions.
- Keep unprotected execution available only to explicitly designated computer test configurations.
- Confirm diagnostic memory is reserved exclusively while the tests run.
- Verify boot-loop protection and recovery markers.
- Preserve plugin identity, version information and missing-plugin handling.
- Do not reduce available sample memory for projects that do not use plugins.

Prepare the separate diagnostic firmware for review.

Hardware acceptance should proceed in this order:

1. Watchdog recovery without loading a plugin.
2. Memory-protection self-test.
3. One plugin synthesiser.
4. Multiple plugin synthesisers.
5. CPU usage, playback stability and project recall.

Use a spare SD card and test projects initially.

Continue towards supporting the complete Polyend plugin ecosystem, including PHZ, OXIDE and any engines requiring their own sample storage.

Plugins must remain separate from the normal production firmware until their reliability has been demonstrated.

## 4. Complete v1.26.0

Retain all completed features:

- 64 sample slices and Break Lab.
- Advanced conditional triggering.
- Eight performance scenes.
- Mixer and synth macro snapshots.
- Continuous preset morphing.
- Sidechain ducking.
- Song section and stem export.
- Envelope and filter visualisation.
- Variable-rate resampling.

The new Chance effect values are provisionally accepted. Document clearly that older firmware plays notes using unsupported conditions unconditionally.

Complete the following next:

### A. Synth freeze and bounce — high priority

Implement TG-119 and TG-135.

Provide a practical workflow for rendering synthesiser parts into sample instruments.

Investigate:

- Dry rendering before master processing.
- Correct playback level.
- Preservation of note timing.
- Release tails and sustained notes.
- Pattern and song context.
- Automatic sample naming.
- Reversible replacement of synthesiser parts.
- Recovery of original notes, patches and automation.
- Releasing synth resources after freezing.
- Unfreeze functionality where practical.

Avoid applying master processing twice.

### B. Break Lab and sampling

Continue outstanding roadmap items covering:

- Single-hit processing.
- Groove extraction and manipulation.
- Drum layering.
- Multisample instruments.
- Transient detection.
- Vintage sampling.
- Advanced slicing.
- Sample editing and resampling.

Preserve Jamie's existing real-time Akaizer sound and behaviour.

Prioritise functionality useful for Jungle, Drum & Bass, Speed Garage and UK Garage.

### C. Synthesiser development

Continue:

- Modulation matrix improvements.
- Editable graphical envelopes.
- Filter and oscillator visualisation.
- Preset morphing refinement.
- Macro controls.
- Preset browsing and categorisation.
- Remaining synthesiser workflow improvements.

Discrete parameters may switch at the midpoint when continuous interpolation is not meaningful. Continuous parameters should morph smoothly.

### D. Mixing and effects

Proceed with the engineering preparation for:

- Software master EQ that is included in rendered exports.
- Individual track EQ.
- Improved mixer snapshots.
- Performance automation.
- Remaining dynamics and creative effects.

Develop master EQ first where memory permits. Assess per-track EQ using measured processor availability before committing to an expensive implementation.

Keep new processing bypassed by default so existing projects retain their sound.

## 5. Memory and performance

Current v1.26.0 memory availability:

- ITC: 656 bytes free.
- DTC: 5,792 bytes free.
- External RAM: approximately 8.9 KB free.

Continue investigating safe ways to recover memory, including:

- Temporary buffer reuse with verified ownership.
- Moving appropriate non-real-time code out of fast instruction memory.
- More compact data structures.
- Reducing unnecessary persistent allocations.
- SD-based storage for non-real-time assets.
- Reusing existing processing and rendering infrastructure.

Do not remove existing features simply to recover memory.

Do not sacrifice audio quality, established performance optimisations or normal sample capacity without discussing the trade-off with Jamie.

Distinguish estimated processor costs, emulator measurements and actual Tracker+ measurements.

## 6. Project backup and recovery

Continue the entire Project Archive and Recovery workstream.

Ensure portable projects account for:

- Samples and streamed samples.
- Instruments.
- Wavetables.
- Impulse responses.
- Custom effects.
- Synth presets.
- Extended slice information.
- Break Lab settings.
- Plugin dependencies and versions.
- Future instrument and plugin types.

Jamie's sample collection is approximately 600 GB. The solution should collect project dependencies without requiring him to duplicate his entire sample library or manually resave every existing project.

## 7. Continuous development

Continue the approved roadmap workstreams in parallel where practical:

- A: v1.26.0 feature completion.
- B: Memory and performance optimisation.
- C: Plugin synthesiser diagnostic development.
- D: Break Lab, sampling and creative tools.
- E: Project portability, backup and recovery.
- F: Remaining Polyend CE 1.1.1 integration.

Report risks to existing Twisted adaptations as warnings with practical solutions.

Do not introduce unnecessary approval gates or stop unrelated development because one feature needs further investigation.

Routine implementation, refactoring, computer testing and engineering investigations should continue without repeatedly requesting permission.

Paid GitHub builds, publication and merging into `main` still require Jamie's explicit approval.

## 8. Roadmap continuity

Maintain the complete 238-item development register.

Current recorded status:

- Released: 102
- Hardware verified: 17
- Computer tested: 50
- Partially implemented: 13
- In development: 6
- Proposed: 42
- Deferred: 1
- Rejected: 7

The current combined released, hardware-verified and computer-tested progress is approximately 71%.

Do not lose outstanding roadmap items or classify partially implemented functionality as complete.

The long-term objective remains completion of the entire agreed roadmap, not merely preparation of the next firmware package.

## 9. Next checkpoint

Prepare a consolidated engineering review containing:

- Completed development and roadmap IDs.
- Exact branches and commit hashes.
- Remaining features.
- Final mandatory regression results.
- Memory and stack measurements.
- Known limitations.
- Plugin diagnostic readiness.
- Proposed v1.26.0 firmware contents.
- One consolidated hardware checklist.
- Only genuinely necessary owner decisions.

Prepare v1.26.0 for one GitHub build when ready, subject to Jamie's approval.

**Proceed now. Maintain development momentum, finish outstanding functionality and continue through the roadmap without unnecessary interruptions.**