Twisted Tracker — Final Phase 2 Release Preparation

Proceed with the final release preparation for v1.21.0, based on the accepted fc60c05 firmware.

1. Scope

* Proposed stable release: v1.21.0 for Tracker+ only.
* MIDI clock input/output testing waived by Jamie and documented as untested.
* All previously accepted hardware results remain valid.
* TG-111, TWP-078, TWP-079 and TG-152 remain separate future development work.

2. Release preparation

* Protect and verify the v1.20.1 emergency recovery firmware.
* Correct the publishing workflow so pushes to main cannot overwrite existing releases.
* Prepare the release branch from fc60c05.
* Preserve the existing DSP, sound quality, sample capacity, memory configuration and project compatibility.
* Include the 512 CRAFTY presets, updated manual, release notes, checksums and recovery instructions.
* Prepare for one final production build. Avoid unnecessary recompilation.

3. Engineering checkpoint

Provide ChatGPT with:

* Exact proposed release commit.
* Changes relative to fc60c05.
* Recovery protection evidence.
* Release workflow changes.
* Known limitations.
* Confirmation that the proposed production build will be the exact artifact subsequently published.

Stop for ChatGPT’s review and Jamie’s approval before triggering CI.

4. Final firmware

Following approval, produce:

TrackerPlus_Twisted_1.21.0.ptf

Provide a working direct download link, build identifier, SHA-256 and automated test results.

5. Jamie’s final hardware checklist

Only the following tests are required:

1. Install the firmware and confirm version 1.21.0.
2. Play an existing busy project for three minutes.
3. Check CRAFTY and SUB2 playback.
4. Load a CRAFTY factory preset.
5. Load a saved CRAFTY preset containing an external wavetable.
6. Browse wavetable presets during playback and listen for glitches.
7. Use normal Edit → Save As and reload the saved patch.
8. Save the project, restart and confirm correct sound recall.

No repeat diagnostic campaign or MIDI clock testing is required.

6. Restrictions

Do not merge to main, publish the release, trigger CI or begin the next development phase without explicit approval.

The priority is completing Phase 2 safely, not adding new functionality.

## Ruling of 25 Dec 2026, 12:24 (ChatGPT, sent by Jamie)
- Firmware source of `292823a` accepted. Packaging and single-build publication accepted subject to: (1) verify the full 64-character SHA-256 of the accepted `fc60c05` firmware; (2) verify that the release tag points to the approved, tested commit before the draft is made public; a mismatch must prevent publication.
- Preserve all existing release checks and branch protections. Report the revised commit.
- Next approved scope: one production build of v1.21.0, Tracker+ only, **subject to Jamie's explicit build approval**. Then provide the download link, full SHA-256, engineering results and release package.
- Do not merge, publish or start TG-111. Stop for final engineering review and Jamie's eight-step hardware test.

## Ruling of 25 Dec 2026, 12:59 (ChatGPT, sent by Jamie): Option A
- No further compilation. Correct the artifact folder path; check-only run on the existing firmware and accepted files: full accepted SHA-256, RAM layout, ITC, stack.
- Preserve the original results and artifact; link the evidence to the original firmware SHA-256 and commit.
- A narrow publication exception for this run is acceptable only after all outstanding checks pass; general release rules are not weakened. Return results and download link; **stop before publication or merging**.

## Ruling of 29 Dec 2026, 12:15 (ChatGPT, sent by Jamie): CE integration and continuous development
- **D1:** continue the safe CE 1.1.1 integration. `.psyn` host on a separate prototype branch. No reduction of sample memory. Preserve synth identities, stock engines, sound, project compatibility.
- **D2:** repeat the current Song Mode pattern when the next is not ready. Keep the correct pattern identity, prevent accidental overwrites, keep clock sync, switch at a valid pattern boundary, handle persistent read failures safely.
- **D3:** Analog Kick: a targeted short fade; attack and decay preserved; deterministic audio comparison.
- **D4:** build all 18: TG-011, 012, 013, 016, 017, 019, 021, 028 · TG-034, 037, 038, 039, 044 · TG-064 to 068.
- Reuse the sample editor and DSP; audit upstream overlap first. Sample processing reversible, or with explicit non-destructive saving. Protect originals, project data and memory.
- Continue without stopping between tasks; escalate only architecture, owner decisions, essential hardware checks. Meaningful firmware milestones; no repeat of accepted CRAFTY tests. Keep the roadmap by ID. All release and build restrictions stay.

## Ruling of 29 Dec 2026, 14:54 (ChatGPT, sent by Jamie): Milestone 1 review and continuation
- `e7cb490b` reviewed. **Milestone 1 is provisionally accepted for continued development, not final hardware acceptance.**
- **D5 approved:** only the new Volume OFF command. Roll, Random Volume and existing projects play as before.
- **D6:** measure both stereo retrigger versions, with a level-matched A/B. No change to playback without approval.
- **D7 deferred:** no USB recording change; keep the memory for the wider roadmap.
- Limitations to record: Break Lab's 48 markers against 64 divisions; gain, reverse and lock not stored; no Undo for Keep Slices; Auto Slice sample-memory corruption. Do not claim full implementation where limits remain. Resolve corruption risks before the affected function goes into a release.
- Continue Milestone 2 and later approved workstreams; consolidate builds; owner tests only for new or changed functions.
- v1.21.0: ChatGPT's final engineering review was completed and accepted for hardware testing on 25 December. Only Jamie's hardware acceptance and separate publication approval remain. Do not reopen it without new evidence.

## Ruling of 29 Dec 2026, 15:45 (sent by Jamie): D6 and D8
- **D6 approved:** Polyend's stereo start correction. The 70 sample-identical song comparisons stay as regression evidence.
- **D8 approved:** the optional `.psyn` prototype with project-specific memory. Conditions:
  - no less sample memory for existing projects or projects with built-in synths; plugin memory only when required
  - measure the complete run-time memory of each plugin; show the remaining sample memory clearly
  - never delete, shorten or unload a sample for a plugin; refuse safely when memory is short
  - synth numbers, project compatibility and sound stay
  - on its own branch until independently reviewed
- Continue all other approved work in parallel.

## Ruling of 29 Dec 2026, 16:58 (sent by Jamie): independent review and continuous development
- v1.21.0 publication: PASS; Jamie's hardware check still outstanding. Milestones 1 and 2 (`1377bca1`) provisionally accepted. Milestone 3 (`5944d255`) and the plugin prototype (`d3c79dca`, isolated branch) continue. Accepted work is not reopened without a genuine regression.
- **File manager:** complete it. Safe copy, move, rename, delete; recovery from interruption and power loss; protection against card corruption and a full card; no accidental overwriting of projects; backward-compatible folder migration; progress and cancel; sample and project references stay valid.
- **.psyn:** 95 to 174 KB per plugin acceptable in principle. Full sample capacity without plugins; show each plugin's real memory need; never remove or shorten samples; keep synth numbers and projects; detect missing plugins, safe recall; check CPU, polyphony, memory; respect Polyend's licence.
- **Freeze guard:** the 8 ms limit is longer than the 2.9 ms audio block. Examine recovery, interrupts, registers and stack, half-filled buffers, repeated faults. **No hardware test and no production integration of the plugin host until the guard has been independently reviewed and verified.**
- Workstreams A to F in parallel; go on to the next approved item without waiting. Regression tests locally, evidence kept; hardware packages consolidated; accepted CRAFTY and SUB2 tests not repeated without a specific risk.
- **No paid GitHub build, merge to main or publication without Jamie's approval.**
- Register: tell apart implemented, locally tested, hardware verified, partly implemented, proposed. Decisions go to Jamie in one short report.

## Ruling of 30 Dec 2026, 09:45 (sent by Jamie): continuous roadmap development
- Milestone 3 and the `.psyn` prototype provisionally accepted for continued development. Development authorised in parallel; an open decision or review in one workstream does not stop the others.
- A: finish the upstream assessment, bring over the remaining approved CE improvements, **TWP-083 first**. B: plugin browsing, choice, parameter editing, presets, project storage, missing plugins, recovery; full sample memory without plugins; measure peak CPU, memory, callback deadlines; **stays isolated until independently reviewed**. C: finish the file manager; CE-023, 024 with preview, conflict handling, rollback and recovery; assess copying during streamed playback. D: Break Lab, vintage stretch, transients, slicing, groove extraction, sample clean-up. E: assess, and develop items already approved; proposals for the rest.
- Measure internal RAM, sample RAM, flash, stack and peak CPU separately. No change of clock or FlexRAM. Tell apart simulation, host tests and hardware.
- Hardware tests: consolidated milestone packages; owner checks only for new or changed functions and essential stability. No repeat of CRAFTY, SUB2 or accepted functions.
- Paid builds, flashing production firmware, merges to main and releases keep their explicit approval.
- Every milestone report: branch and commit, IDs, tests, memory and CPU, defects and limits, decisions, next work, percentage; implemented, host-verified, hardware-verified and released kept apart.

## Ruling of 30 Dec 2026, 11:57 (sent by Jamie): next milestone
- **Sequencer set approved:** rotate, shift, humanise, Pattern Mutate (intensity, locks, Undo, Revert, Keep), speeding and slowing rolls, length per track, polymeter, song loops and named sections. Existing patterns play as before; new behaviour is opt-in; a warning where older firmware can't follow track lengths; no silent loss of project data. Verify swing, micro-timing, MIDI timing, pattern ends, song changes, CPU.
- **v1.22.0 scope approved:** Milestone 2 plus TWP-083. Prepare it for ChatGPT's review. **Ask Jamie before the GitHub build and before publishing.** The 8 checks of v1.21.0 stay outstanding.
- Go on with all approved workstreams in parallel. Mind the Twisted adaptations (CRAFTY, Mutate, SUB2, libraries, wavetables, NOTE shortcuts, reverb tails, optimisations): protect the function, not the code; refactoring is allowed. Flag a harmful upstream change with its effect and a solution; escalate only significant loss, risk or slowdown.
- No unnecessary intermediate builds; one consolidated owner checklist per package. No new approval gates.
- Reports: complete and partial IDs, branches and commits, tests, memory and speed, conflicts with existing adaptations, decisions, next work, progress.

## Ruling of 30 Dec 2026, 14:10 (sent by Jamie): one build of v1.22.0
- ChatGPT provisionally approved the preparation. **One GitHub build** from `release/1.22.0`, `6b2435d5`: build and package only, no publication, no merge. **Used: run 52766923991, failed in a test program** (docs/tasks/release-1.22.0.md). A second build needs Jamie's approval.
- Keep all release checks, report every failure. Explain the 8 bytes of ITC (done, same document). Give the package and the ten-step list. ChatGPT reviews the build before Jamie flashes it.
- **The Tracker+ comes first.** Limits of the original Tracker's flash are recorded as warnings and do not hold back the Tracker+.
- Go on with CE-003 (same sound) and CE-031 (text viewer), and with all other approved workstreams while build and hardware test are pending. No new approval gates.

## Ruling of 30 Dec 2026, 16:22 (sent by Jamie): correction branch and Milestone 5
- **Original Tracker retired** from future Twisted builds; its firmware and source history stay. Tracker+ first, Mini where practical.
- **TWP-084 approved:** correct the right side of streamed samples (end, fade-in after gaps); verify; document the change in sound.
- `release/1.22.0` to `1adec0fb` and **one more GitHub build**, firmware scope and workflow unchanged; no publication, no merge. **Used: run 52790830383, failed on one release check** (docs/tasks/release-1.22.0.md).
- Milestone 5 provisionally accepted. No `project.nfo` pop-up for now. Measure the real CPU saving of mono samples in the next consolidated hardware test; emulator counts are not hardware results.
- All approved workstreams go on in parallel. Local checks with GitHub-compatible compiler versions. No new approval gates.

## Ruling of 30 Dec 2026, 18:10 (sent by Jamie): CE-001 display
- Reopen the decision against Polyend's full display rework: a small loss of sample memory is acceptable **if a useful benefit is shown**. Compare A (now), B (background sending, no sample memory) and C (whole rework); try to recover the 96 KB. Table, measured results where there are any, emulation and hardware kept apart, a recommendation.
- Local work first; hardware comparison goes into the next consolidated test, **no separate paid build**. All other approved workstreams go on. Result: docs/tasks/display-ce-001.md.

## Ruling of 30 Dec 2026, 19:59 (sent by Jamie): third v1.22.0 build, Milestone 6, CE-001
- `33a6eb68` approved; **one further GitHub build** from it, no publication, no merge. **Used: run 52828914988** (docs/tasks/release-1.22.0.md).
- Milestone 6 provisionally accepted. CE-001 **version C provisionally approved**.
- Watch the free external RAM and look for more without losing functions: an engineering matter, not a restriction.
- Display comparison and mono sample measurement go into a future consolidated hardware test, no build only for them: docs/tasks/hardware-test-next.md.
- All approved workstreams go on in parallel: plugin synths, System folder migration, Break Lab, vintage sampling, sequencer, remaining CE integration. Give the v1.22.0 package and the ten steps when ready. No new approval gates.

## Ruling of 30 Dec 2026, 21:06 (sent by Jamie): v1.22.0 to hardware test, Milestone 7
- Run 52828914988 (`33a6eb68`) **approved for Jamie's hardware test**, only that package; no further build. Publishing and merging wait for his ten-step results.
- Milestone 7 provisionally accepted. Go on: safe memory work, subfolders for the other libraries, file management, System folder, plugin synths. **Shared temporary buffers must not be able to conflict in use.**
- Whole roadmap in parallel, without waiting for the hardware results: rest of CE 1.1.1, `.psyn` host, Break Lab, vintage sampling and timestretch, sequencer and Pattern Mutate, **groove extraction and manipulation**, Song Mode, offline processing, synth workflow, library and project management. First what helps making Jungle, Drum & Bass and Garage.
- Tracker+ first; risks to Twisted adaptations as warnings; routine conflicts by own judgement; packages only as meaningful milestones; register and STATUS.md kept current.

## Ruling of 30 Dec 2026, 23:21 (sent by Jamie): v1.22.0 accepted, next milestone
- v1.22.0: **10 PASS, 0 FAIL**; merge and publication authorised. **Done.** External MIDI clock stays untested.
- New, with IDs: **TG-153** CRAFTY library from 512 to 2,048 original, checked presets (all present ones and their IDs stay; Jungle, D&B, Reese, Speed Garage, UKG, House, atmospheres first); **TG-111 may be built**, and **TG-156** the same browser for preset libraries (one click one item, SHIFT ten, predictable scrolling, categories, favourites, loading waits during fast turning; assess SUB2, DX7, plugin synths); **TG-155** Break Lab: Akaizer stretch of single hits in percent and musical length, audition, reset, non-destructive; assess pitch, filter, bit depth, envelopes per slice; originals are kept; **TG-154** impulse responses for Convolution Reverb (rooms, halls, plates, springs, gated, dub, experimental; original or suitably licensed; in folders).
- All approved workstreams go on in parallel; no new approval gates, no repeated hardware tests. Prepare the next substantial firmware milestone for one review.
- Work: `feature/milestone-9`, docs/tasks/milestone-9.md (31 Dec): built, for review. Still open from this ruling: favourites for SUB2, DX7 and plugin synths (TG-156).

## Rulings of 31 Dec 2026, 01:11 and 01:18 (sent by Jamie): Sample Editor Akaizer; Milestones 8 and 9
- Paula's CHOPPAGE and the Tracker's Akaizer play mode sound perfect and **are not to be changed**. Find the cause of the Sample Editor's difference, correct it, use the solution for Break Lab's single slices. **Done: TWP-085**, `fix/akaizer-stereo` `092730b3`, docs/tasks/release-1.23.0.md.
- Milestones 8 and 9 **provisionally accepted**. Go on in parallel: memory, favourites in all synths, plugin host, System folder migration. One consolidated package; no builds for single improvements.

## Ruling of 31 Dec 2026, 01:26 (sent by Jamie): v1.23.0
- **Prepare v1.23.0 first**, within 24 to 48 hours if ready: everything finished from Milestones 3 to 9. Don't wait for the `.psyn` host or unfinished features. Local build, regression and memory checks, one short review package, one hardware checklist; then ask for **one** GitHub build. Other roadmap work goes on in parallel.
- Work: `release/1.23.0`, docs/tasks/release-1.23.0.md. **No build, merge or publication is authorised yet.**

## Ruling of 31 Dec 2026, 02:56 (sent by Jamie): v1.23.0 build
- Candidate, Milestones 3 to 9, TWP-085 and the release tools reviewed and **provisionally approved** for hardware acceptance. **One GitHub build** of `release/1.23.0` `88639317`, `measure_too` on. **Used: run 52890045417.** No publication, no merge into `main`.
- Give Jamie the package, results and the 12 steps; the optional measurements stay separate from them.
- All other approved work goes on, above all the plugin synth host and the remaining creative features. No new approval gates, no repeats of accepted checks.
- **Result:** the run stopped at a missing test tool on GitHub (numpy), firmware not concerned; no package was made. Repair `fix/release-1.23.0-numpy` `29d76f2c`; another build needs Jamie's approval: docs/tasks/release-1.23.0.md.
- **31 Dec, 03:43 (Jamie, "Yes"):** `release/1.23.0` moved to `29d76f2c`; one more build of 1.23.0 with the measuring images; no publication, no merge.
- **Result:** run 52896063492, all checks passed; docs/tasks/release-1.23.0.md. Waits for the 12 steps.

## Ruling of 31 Dec 2026, 10:35 (sent by Jamie): go on during the hardware test
- `release/1.23.0` `29d76f2c` stays **unchanged** while Jamie tests it. Development goes on without waiting, on separate branches: creative effects, Break Lab, Jungle tools, plugin synths, CRAFTY, CE integrations. The aim is the whole roadmap.
- Protect the Twisted adaptations, above all the live Akaizer; sample memory and real-time performance first. Local builds and tests continuously. Risks are reported as warnings, not turned into restrictions.
- Hardware tests only per consolidated milestone. The register is the authoritative roadmap.
- **Prepare the next consolidated candidate for engineering review.** Paid GitHub builds, publishing and merging into `main` each need separate approval.

## Ruling of 31 Dec 2026, 12:19 (sent by Jamie): Milestone 10
- Milestone 10 `69a2d7a9` **provisionally approved** for continued development. Go on in parallel; don't wait for Jamie's results. v1.23.0 stays unchanged.
- CRAFTY search: more than 512 results (pages). Backup: interrupted writes, full card, repeated backups. Plugin host: go on with the review of guard, memory and compatibility. Break Lab: drums, layering, beats. Correct STATUS.md.
- **Prepare a consolidated v1.24.0 candidate**, with whatever Jamie finds in v1.23.0. No paid GitHub build and no publication from this review alone.

## Ruling of 31 Dec 2026, 14:12 (sent by Jamie): combined instruction
- Full text: docs/specs/COMBINED_INSTRUCTION_2026-12-31.md. v1.24.0 `8863259d` **provisionally approved** for continued development. v1.23.0 `29d76f2c` stays unchanged; the leftover backup folder needs no build of its own.
- **New, high priority: Project Archive & Recovery** (TG-157 to 178), docs/specs/PROJECT_ARCHIVE_AND_RECOVERY.md. Order: scanner, integrity, Collect All, restore, relink, incremental, plugins, batch. First useful part in v1.24.0 or v1.25.0.
- `.psyn` host goes on as a prototype. Don't call the freeze guard a guaranteed deadline. Production and hardware tests wait for the independent review.
- Register statuses: Proposed, Approved, In development, Partially implemented, Implemented, Computer-tested, Hardware-verified, Released. GitHub builds, publishing and `main` need separate approval. Report: section 8.

## Ruling of 31 Dec 2026, 15:03 (sent by Jamie): v1.23.0 failed on the Tracker
- `29d76f2c` froze at "Opening last project..." in a loop. **Not approved for publication.** v1.22.0 is back on the Tracker.
- Find the cause with the exact image; add Safe Boot and automatic recovery from repeated failed starts; keep all projects, wavetable numbers and user data. **The cause is fixed before the next firmware package.** Other work goes on in parallel.
- **Result:** TWP-086, TG-179, docs/tasks/twp-086-start-freeze.md. A GitHub build needs Jamie's approval.
- **31 Dec, 17:51 (Jamie, "yes"):** one GitHub build of `release/1.23.1` `5f3e8eb1`, for his hardware test only; no publication, no merge. **Used: run 53011807764.**
- **Result:** every check passed (54 of 54 tests, 14 release checks, memory as reviewed). `TrackerPlus_Twisted_1.23.1.ptf` SHA-256 `e2fd9595a161b9109f0c053df01ba0b982e23685b016dc6d46068c9674ebf4c7`. Read from the build log: the workspace can't reach GitHub's artifact storage. Waits for the six checks in docs/tasks/twp-086-start-freeze.md.
- **31 Dec, 19:41 to 19:44 (Jamie):** the first answers to the six checks came from **v1.22.0**, the update had not been installed. They say nothing about v1.23.1. Its real results follow.
- **TWP-088**, `fix/1.23.1-shift-start`: found on the computer only, in a model of the button chip: a Shift held at power-on *may* be missed. **Not seen on a Tracker.** Whether it goes into v1.24.0 waits for checks 4 and 5. Merged locally, not pushed: release/1.24.0, feature/project-archive, feature/psyn-prototype.
- **31 Dec, 19:52 (Jamie):** v1.23.1 installed, 6 of 6 checks passed. TWP-088 is not needed and in no release branch; the local merges are undone.
- **31 Dec, 21:23 (Jamie):** v1.23.1 passes all twelve steps of docs/tasks/release-1.23.0.md on the Tracker+. Wish from step 6: hits missed in an Amun Re break (Slice Auto or Break Lab not yet known).
- **31 Dec, 21:24 (Jamie):** "yes": `main` moved to `5f3e8eb1`, v1.23.1 published by run 53040722409 with the tested file. This approval is used.
- **31 Dec, 21:26 (Jamie):** it was **Slice Auto** that missed the hits. Now TWP-089.

## Ruling of 31 Dec 2026, 22:59 (sent by Jamie): v1.24.0 integration and continuous development
- Full text: docs/specs/INTEGRATION_INSTRUCTION_2026-12-31.md. Baseline v1.23.1 `5f3e8eb1`. **Slice Auto `93c9c846` approved.** v1.24.0 takes Milestones 10 and 11, Slice Auto, and the Project Archive once its integrity gaps are closed. One consolidated candidate; accepted hardware tests are not repeated without a specific concern.
- Project Archive: sounds by content (TG-177), no wrong sounds when something is missing or DX7 is full, no duplicates, safe restore, incremental, batch and automatic backups. Jamie must not have to copy his 600 GB library or resave every project.
- Plugin synths go on independently and don't hold up v1.24.0: combined CPU limit, deadlines, memory protection, false alarms, identity and versions, presets. Production and hardware tests wait for the review of the guard.
- All other approved workstreams go on; the live Akaizer is protected; risks are warnings with solutions.
- **Ask before the paid GitHub build, publishing, or merging into `main`.** At the checkpoint: branches and commits, IDs, results, limits, memory and CPU, percentage, scope, one checklist, decisions.
- **Result:** docs/tasks/release-1.24.0.md, docs/tasks/project-archive.md, docs/tasks/psyn-prototype.md.

## Ruling of 1 Jan 2027, 01:36 (sent by Jamie): v1.24.0 final engineering review
- `c269708b` **provisionally accepted**. Before the build, two issues: (1) wavetables by content, the original stays known when a file is missing, changed or unreadable, no silent substitute, no fallback over the original; (2) `patterns/twistedSounds` survives interrupted writes, failed renames, full cards and power loss; legacy and damaged are told apart; a damaged one is not written over automatically. Regression tests on FAT32 and exFAT.
- Scope of v1.24.0 stays. Then all checks, the exact commit, and **ask for one GitHub build. Do not publish or merge.** One checklist for new and changed functions only, with a spare card, and backups during playback on test projects first.
- Plugins: `fecfe232` provisionally accepted; go on isolated (load, deadlines, memory protection, false alarms, identity and versions, presets, recall, archives). Production and hardware wait for the review of the protection.
- The whole roadmap goes on in parallel: CE 1.1.1, Break Lab and jungle tools, groove, vintage sampling, sequencer and Song Mode, automatic backups, synths, memory and CPU. Concerns as warnings with solutions; no repeated permission for routine work.
- **Result:** both resolved in `1e18baeb`, docs/tasks/release-1.24.0.md.
- **1 Jan, 02:45 (Jamie, "Yes"):** one GitHub build of `release/1.24.0` `1e18baeb`, for his hardware test only; no publication, no merge. **Used: run 53077860725.**
- **Result:** the run failed before compiling (a stray link of mine in the repository), docs/tasks/release-1.24.0.md. Corrected in `2ab5e127`, same firmware source. **That approval is used; a second build needs a new one.**
- **1 Jan, 08:39 (Jamie, "Please proceed"):** a second GitHub build of `release/1.24.0`, `2ab5e127`, for his hardware test only; no publication, no merge. **Used: run 53114307514.**
- **Result:** run 53114307514 passed, 58 of 58 and 14 of 14. Next: Jamie's hardware test (the checklist in docs/tasks/release-1.24.0.md), then his separate yes to publish.

## Ruling of 1 Jan 2027, 09:40 (sent by Jamie): next development phase, v1.25.0
- Full text: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_v1.25.0.md. `2ab5e127` (run 53114307514) **approved for hardware acceptance**; keep that artifact, no rebuild without a genuine defect. Publishing and merging need Jamie's separate yes. Development does not wait for the test.
- v1.25.0: A the test · B archive: TG-170, 171, 172, 175, 176, 164, 166, 167 (backups give way to playback; look for a way without 16 KB more external RAM; nothing is deleted automatically) · C plugins, isolated, from `48f20e70`: MPU protection with guard and fault handlers, budget, versions, diagnostic firmware · D creative: finish TG-013, 029, 033, 047, 056, 088, 103, 105; begin TG-001, 002, 078, 086, 087, 092, 096, 107, 108, 112, 113 · E CE-002, 005, 010 to 017, 019, 020 · F memory, stack, stalls (TWP-068, 077).
- **No paid build, release or merge without Jamie's approval.** At the checkpoint: the eight points at the end of the instruction.

## Ruling of 1 Jan 2027, 14:33 (sent by Jamie): v1.25.0 consolidation
- Full text: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_v1.25.0_consolidation.md. `2fa961a1`, TWP-091 and the plugin memory protection `147f3b27` provisionally accepted for continued development.
- **No v1.24.1 build.** TWP-091 goes into v1.25.0. The v1.24.0 artifact, its hardware results and the recovery firmware stay.
- First: TG-180, 181, 112, 113, 105, 176, 164; review TG-072, 088; study more than 48 slices, backward compatible. Parallel Compressor: punchier on breaks, compared at matched levels.
- Plugins stay isolated: full suite again; proposal for a diagnostic firmware.
- CE: 002, 005 keep ours; 010 to 014 stay built in; 015, 016 as plugins; 017, 019, 020 to be developed; 033 later.
- Then a clean rehearsal, manual, one checklist, and **ask Jamie for one GitHub build**. Publishing and merging stay separate.

## Ruling of 1 Jan 2027, 18:10 (sent by Jamie): build of v1.25.0, then v1.26.0
- Full text: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_v1.25.0_build_and_v1.26.0.md. `b687f922` (source `c6be8a50`) provisionally accepted.
- **One GitHub build of `release/1.25.0` `b687f922`, for hardware acceptance only; no publication, no merge. Used: run 53178505083, passed 62 of 62 and 14 of 14.**
- **64 slices: way B approved**, on a branch of its own: old projects and sounds unchanged, octaves, copy, undo, archive, older firmware with warnings, exports, streamed samples. Real-time Akaizer untouched.
- **Plugins:** work on the diagnostic firmware provisionally approved, isolated, from `725c4135`: own stack, registers, cache, nested interrupts, watchdog and boot loops, budget, presets, versions, archives. Full suite, then the exact candidate for review and a separate yes to build.
- **v1.26.0** goes on without waiting for the hardware results: Break Lab and resampling, freeze and bounce, multisamples; preset morphing, macro snapshots, matrix, envelope, filter and oscillator pictures; conditions, scenes, arrangements, section stems; master EQ, soft clip, ducking, mixer snapshots. Practical for Jungle, DnB, UKG first. Measure the cost before expensive DSP.
- Recover DTC. Any further paid build, release or merge needs Jamie.
- **State, evening:** docs/tasks/checkpoint-2027-01-01.md. Goes on with v1.26.0 (its section 6); plugins wait for the review.

## Ruling of 1 Jan 2027, 20:59 (sent by Jamie): independent review and next phase
- Full text: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_review_and_next_phase.md. v1.25.0 `b687f922` approved for hardware testing; no further build of it without a fault.
- **64 slices:** correct `MoreSlices.cpp`: failed writes reported, missing and damaged told apart, 49 to 64 never lost silently, replaced instruments. Full suite on the final integrated commit.
- **Plugins:** `PluginCheck.cpp` writes only to memory kept for it; a failed check can't damage live memory or stacks; invalid protection or stacks: no plugin runs. Separate diagnostic firmware, nothing of it in production.
- **v1.26.0:** conditions, scenes, macro snapshots, freeze and bounce, filter picture, envelope, variable-rate resampling, snapshots, ducking, **continuous preset morphing where possible**, EQ feasibility, rest of CE 1.1.
- No routine permissions. Paid builds, publishing and release promotion: only with Jamie's explicit yes. Hardware checks in few, meaningful steps. Register of 238 items stays complete. Next: the review package of section 9.
- **State, night:** all points answered in docs/tasks/review-package-2027-01-01.md. Open from the list: freeze and bounce, drawing envelopes by hand, EQ (studied).

## Ruling of 1 Jan 2027, 22:44 (sent by Jamie): second review and next phase
- Full text: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_second_review.md. Provisionally accepted for continued development: v1.26.0 `196877f6`, 64 slices, `diag/plugins` `0fa3f3e4`. New Chance numbers accepted; say clearly that older firmware plays those notes every time.
- **64 slices:** `toProject()` must act on an unreadable or damaged companion; no stale slices on a replaced instrument, even with the same length and first 48; tests for save, export, Collect All, ZIP, restore.
- **Plugins:** no plugin on hardware without fence, own stacks and a working watchdog (nullable functions in PluginGuard, PsynEngine); unprotected only in named computer tests. Hardware order: watchdog, self-test, one plugin, several, load and recall.
- **v1.26.0 next:** freeze and bounce (TG-119, 135) first; then Break Lab, synths, master EQ (off by default, in exports), memory recovery, archive.
- One GitHub build of v1.26.0 when ready, only with Jamie's yes. No build of v1.25.0 without a defect.
- **State, 2 Jan:** 64 slices, plugin paths, freeze, bounce and EQ in exports done; docs/tasks/review-package-2027-01-01b.md. v1.26.0 waits for the review, then for Jamie's yes to one build.

## Ruling of 2 Jan 2027, 01:53 (sent by Jamie): finish v1.26.0, begin v1.27.0
- Full text: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-02_v1.26.0_completion_and_v1.27.0.md. v1.26.0 `a60d7012`, plugins `b3a745b9` provisionally accepted; don't reopen without a regression.
- **Freeze, three corrections:** the patch is safe before notes are replaced, with its wavetables and in archives; Unfreeze notices later edits, warns, offers a way; a frozen instrument is known by more than its length.
- Then the suite, release candidate, **ask Jamie for one GitHub build of v1.26.0** and **one separate diagnostic build of `diag/plugins`**. No more scope for v1.26.0.
- **v1.27.0 in parallel:** A multisamples, B synth workflow, C mixing and effects, D Break Lab and jungle, E portability, F CE 1.1.1. Measure real-time cost; new effects off by default.
- Hardware: only new or changed functions; combine v1.25.0 and v1.26.0 checks in one session; plugins apart.
- **State, 2 Jan:** v1.26.0 candidate `80e220c7` (70 of 70, 14 of 14), plugin test `dae70955` (64 of 64), multisamples on `feature/v1.27.0`. docs/tasks/checkpoint-2027-01-02.md. Both builds wait for Jamie's yes, one each.
- **Ruling, 2 Jan 09:15** (docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-02b_v1.26.0_save_correction_and_v1.27.0.md): v1.26.0, plugin test `dae70955` and multisamples provisionally accepted. Correct one thing in v1.26.0: a failed copy of frozen recovery files must fail the save. Then final candidate; both builds still need Jamie's own yes. v1.27.0 goes on: full multisample workflow with automatic recording, then B to E.
- **State, 2 Jan, midday:** correction done, candidate `cc2da8d7` (71 of 71), plugin test `dae70955`, v1.27.0 `ceda69cc`. docs/tasks/checkpoint-2027-01-02b.md. Both builds wait for Jamie's own yes.
