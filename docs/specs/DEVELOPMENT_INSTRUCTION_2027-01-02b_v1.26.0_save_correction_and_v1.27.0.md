Twisted Tracker — v1.26.0 release preparation and continuous v1.27.0 development

ChatGPT has reviewed docs/tasks/checkpoint-2027-01-02.md, the release documentation and the relevant source code.

1. Engineering acceptance

Provisionally accepted:

* v1.26.0: release/1.26.0, commit 80e220c7 — 70/70 mandatory tests and 14/14 packaging checks passed.
* Plugin diagnostic firmware: diag/plugins, commit dae70955 — 64/64 mandatory tests passed.
* Freeze and Unfreeze improvements.
* Frozen sample identification.
* Frozen patch and wavetable dependency tracking.
* Multisample development on feature/v1.27.0, commit c4bd743a.

Previously accepted functionality should not be reopened without evidence of a regression.

2. Final v1.26.0 correction

ChatGPT identified one remaining project-saving concern.

In core/FileManager/PatternStore.cpp, copyAll() and copySnapshots() do not propagate failures when copying frozen recovery files.

In ProjectSave.cpp, the project can subsequently be marked as successfully saved even if those files were not copied correctly.

Correct this specific issue:

* Propagate failed copies of frozen notes, patches and dependency information.
* Preserve previously valid recovery files.
* Prevent incomplete saves from being reported as successful.
* Verify full SD cards, interrupted saves and failed file copies.
* Verify ordinary project saving, Save As, project duplication and archive restoration.
* Run targeted regression tests and the final mandatory suite.

Do not expand this into another general redesign or verification campaign.

Once corrected, prepare the exact final v1.26.0 release commit for Jamie’s approval of one GitHub build.

3. Consolidated hardware acceptance

The standalone v1.25.0 hardware test is superseded by the consolidated v1.26.0 test.

* Retain the existing 18-step combined checklist.
* Test both versions’ new functionality through one firmware installation.
* Preserve all earlier accepted hardware results.
* Do not repeat unrelated CRAFTY, SUB2 or other previously accepted tests.
* Include the new Freeze and Unfreeze recovery checks.

No separate v1.25.0 build or installation is required.

4. Plugin diagnostic firmware

ChatGPT provisionally approves diag/plugins at dae70955 for a separate diagnostic build.

Prepare one GitHub build, subject to Jamie’s explicit approval.

The diagnostic firmware must remain separate from normal production releases.

Follow the existing eight-step hardware checklist:

1. Watchdog recovery.
2. Memory protection and stack self-test.
3. Single-plugin playback.
4. Multiple-plugin playback.
5. Processor load and audio stability.
6. Save, restart and project recall.
7. Missing plugins and version mismatches.
8. Controlled plugin hang and crash recovery.

Use a spare SD card and disposable projects.

Continue developing OXIDE and the remaining plugin engines independently, including their sample storage requirements.

Do not integrate experimental plugins into production until hardware acceptance demonstrates sufficient reliability.

5. Continue v1.27.0 — Multisample instruments

The initial 16-sample multisample implementation is provisionally accepted for continued development.

Complete the remaining workflow:

* Graphical keyboard and zone display.
* Editable keyboard zones.
* Velocity layers and split points.
* Individual root notes and tuning.
* Automatic mapping from filenames.
* Mapping by audition.
* Instrument saving, loading and duplication.
* Portable instrument exports.
* Project archive and recovery integration.

Automatic multisample recording

Develop a practical automatic sampling workflow for internal and external synthesisers.

Investigate:

* Configurable starting and ending notes.
* Chromatic, semitone and wider interval sampling.
* Multiple velocity layers.
* Note duration and release-tail recording.
* Automatic trimming.
* Silence detection.
* Root-note assignment.
* Loop detection and optional crossfade loops.
* Automatic naming and mapping.
* Memory requirements before recording begins.
* MIDI-controlled external synthesiser sampling.

This should be useful for Jamie’s Virus TI2, Waldorf Iridium, Novation Peak, Akai S1100 and other hardware synthesisers.

The goal is to create playable multisample instruments with minimal manual editing.

6. Continue all remaining v1.27.0 workstreams

A. Synthesiser workflow

* Modulation matrix overview.
* Editable graphical envelopes.
* Oscillator and filter visualisation.
* Macro mapping.
* Preset categories and favourites.
* Improved preset searches across all synthesiser engines.
* Predictable encoder-based preset browsing.

B. Break Lab and creative sampling

* Groove extraction and application.
* Groove manipulation.
* Kick and snare layering.
* Per-slice processing.
* Single-hit Akaizer.
* Drum replacement.
* Break rearrangement.
* Advanced transient detection.
* Vintage sampler processing.
* Reusable break patterns.

Ensure layers, slices and individual drum hits remain synchronised with the original break and pattern timing.

Preserve the established Sample Playback Akaizer and Choppage sound.

C. Mixing and effects

Continue engineering work on:

* Live master software EQ.
* Individual track EQ.
* Mixer automation.
* Dynamics and creative processing.
* Performance controls.

Measure processing requirements before committing to expensive real-time DSP.

New processing should remain bypassed by default so existing projects retain their sound.

D. Project portability

Continue the complete Project Archive and Recovery roadmap:

* Batch backups of existing projects without manually resaving each one.
* Incremental backups.
* Automatic dependency collection.
* Wavetables and impulse responses.
* Multisample instruments.
* Frozen instrument recovery.
* Custom effects.
* Plugin dependencies and versions.
* Safe restoration and relinking.

Do not require Jamie to duplicate his entire 600 GB sample library to back up individual projects.

E. Polyend CE integration

Continue the remaining outstanding CE 1.1.1 items.

Maintain an item-by-item record of:

* Fully integrated functionality.
* Partially integrated functionality.
* Remaining implementations.
* Features superseded by Twisted adaptations.
* Deferred items and their reasons.

Continue investigating processor and memory improvements without replacing superior existing Twisted implementations.

7. Memory and performance optimisation

Fast instruction memory is now a significant constraint.

Continue investigating:

* Safe relocation of non-critical code.
* Smaller implementations of rarely used audio functions.
* Shared temporary buffers with verified ownership.
* Compact data structures.
* SD-backed storage for suitable assets.
* Existing DSP and rendering infrastructure reuse.
* Compiler optimisation opportunities.

Do not remove existing creative functionality simply to recover memory.

Do not reduce normal sample memory, change processor clock speeds or alter FlexRAM without presenting the proposed benefits and trade-offs to Jamie.

Report constraints as engineering warnings with recommended solutions rather than introducing unnecessary development blockers.

8. Continuous development authority

Continue all approved development workstreams in parallel where practical.

Do not wait for:

* v1.26.0 hardware acceptance.
* Plugin diagnostic results.
* Publication of earlier firmware.
* Routine implementation approval.

An outstanding issue in one workstream must not stop unrelated development.

Paid GitHub builds, publication and merging into main continue to require Jamie’s explicit approval.

9. Roadmap tracking

Maintain the complete 238-item development register.

Current position:

* Released: 102
* Hardware verified: 17
* Computer tested: 55
* Partially implemented: 15
* In development: 6
* Proposed: 35
* Deferred: 1
* Rejected: 7

Combined released, hardware-verified and computer-tested progress: 73.1%.

The objective remains completing the entire agreed roadmap.

10. Next checkpoint

Provide:

* Final corrected v1.26.0 release candidate.
* Exact commit hashes for both proposed GitHub builds.
* Regression and packaging results.
* Plugin diagnostic readiness.
* v1.27.0 development progress.
* Updated memory and performance measurements.
* Remaining roadmap items.
* Consolidated hardware checklist.
* Genuine owner decisions only.

Proceed immediately. Finish the targeted v1.26.0 correction, prepare both firmware builds and continue implementing v1.27.0 without unnecessary interruptions.