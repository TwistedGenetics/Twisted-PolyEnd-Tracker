# Development register

All 208 roadmap IDs and 30 added later (`tools/roadmap/additions.tsv`). Made by `python3 tools/roadmap/make_register.py` from `docs/MASTER_DEVELOPMENT_ROADMAP.md` (the owner's text, never edited)
and `tools/roadmap/status.tsv` (edit this one). **Search for an ID; don't read this file whole.**

**Released** = in the published firmware, or a finished document. **Hardware-verified** = tried by Jamie on a Tracker, not published yet. **Computer-tested** = on a branch, automated or emulated tests only: never a proof for the hardware. **Implemented** = written, tests missing. **Partially implemented** = something named is missing. **Proposed** = not approved to build.

| Status | Items |
|---|---|
| Released | 102 |
| Hardware-verified | 17 |
| Computer-tested | 56 |
| Implemented | 0 |
| Partially implemented | 15 |
| In development | 6 |
| Approved | 0 |
| Needs a decision | 0 |
| Proposed | 34 |
| Deferred | 1 |
| Rejected | 7 |

**Released or closed: 110 of 238 (46 %). Computer-tested: 56 more (24 %).** Partially implemented items are not counted.

Workstreams: A upstream and performance, B files and synths, C Break Lab, D sampling and offline DSP, E sequencer and Song Mode, F tests and DSP-Lab.
Decisions D1 to D8: docs/tasks/ce-1.1-assessment.md

## CE — Performance

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| CE-001 | Faster display rendering | Partially implemented | A | D1 | FAILED ON THE TRACKER in v1.23.0 (TWP-086: froze at the start), repaired, and v1.23.1 works on the Tracker (31 Dec); speed not measured; docs/tasks/twp-086-start-freeze.md. Before: feature/display-full 1eea8ad5: Polyend's whole rework without the 96 KB of sample memory; emulated only; version C provisionally approved; comparison in the next consolidated hardware test (docs/tasks/hardware-test-next.md); docs/tasks/display-ce-001.md | Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory |
| CE-002 | Audio engine CPU improvements | Rejected | A | D1 | Our own optimisations stay, unless a measured improvement is shown (ruling of 1 Jan 2027, 14:33) | Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory |
| CE-003 | Single-voice mono sample playback | Released | A | D1 | v1.23.1, 31 Dec, step 2 on the Tracker, a busy project; speed not measured. feature/mono-voices: same sound to the bit; instruction counts of the sample voices 35 to 46 % lower, not measured on a Tracker; not on the original Tracker; docs/tasks/milestone-5.md | Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory |
| CE-004 | Reduced audio output latency | Released | A | D1 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1 (CE a431324b): output taken after the final mix, one block (2.9 ms) sooner; not measured | Latency measured on the unit; no dropouts |
| CE-005 | New synthesiser processing optimisations | Rejected | A | D1 | Our own optimisations stay, unless a measured improvement is shown (ruling of 1 Jan 2027, 14:33) | Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory |
| CE-006 | Memory allocation improvements | Partially implemented | A | D1 | D8, feature/psyn-prototype: a plugin takes 95 to 174 KB of free sample memory, only while loaded | Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory |
| CE-007 | Faster sample and project loading | Released | A | D1 | Opening without copying all samples first: in our source since v1.20 (CHANGELOG) | Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory |
| CE-008 | Compare upstream changes against existing optimisations | Released | A | D1 | docs/tasks/ce-1.1-assessment.md | Overlap, conflicts and risks written down |

## CE — Synth plugin ecosystem

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| CE-009 | Integrate .psyn plugin host | In development | B | D1 | diag/plugins dae70955: as b3a745b9, with a plugin that hangs or crashes on purpose for the last hardware step; seven plugins 0 failed; waits for Jamie's yes to one diagnostic build; docs/tasks/plugin-diagnostic-checklist.md | Old projects open with the right synth and sound; sample memory kept |
| CE-010 | Investigate CRAFTY .psyn port | Rejected | B | D1 | Stays a built-in synth with its number and sound; no plugin version (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-011 | Port SUB2 | Rejected | B | D1 | Stays a built-in synth with its number and sound; no plugin version (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-012 | Port REESE | Rejected | B | D1 | Stays a built-in synth with its number and sound; no plugin version (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-013 | Port JUNO | Rejected | B | D1 | Stays a built-in synth with its number and sound; no plugin version (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-014 | Port existing FM and digital engines | Rejected | B | D1 | Stays a built-in synth with its number and sound; no plugin version (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-015 | Support PHZ phase-distortion synthesis | In development | B | D1 | As a plugin on feature/psyn-prototype (ruling of 1 Jan 2027, 14:33); PHZ loads, plays and is saved there, on the emulator; OXIDE needs a sample store for plugins | Old projects open with the right synth and sound; sample memory kept |
| CE-016 | Support OXIDE sample-based synthesis | In development | B | D1 | As a plugin on feature/psyn-prototype (ruling of 1 Jan 2027, 14:33); PHZ loads, plays and is saved there, on the emulator; OXIDE needs a sample store for plugins | Old projects open with the right synth and sound; sample memory kept |
| CE-017 | Synth plugin version management | In development | B | D1 | feature/psyn-prototype: identity by content, versions told apart, load limits; profiling, updates and recovery to come (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-018 | Detect missing synth plugins on project open | Partially implemented | B | D1 | feature/psyn-prototype: a missing plugin leaves its part silent, says so and keeps its patch and name; docs/tasks/psyn-prototype.md | Old projects open with the right synth and sound; sample memory kept |
| CE-019 | Plugin compatibility and CPU profiling tools | In development | B | D1 | feature/psyn-prototype: identity by content, versions told apart, load limits; profiling, updates and recovery to come (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-020 | Independent plugin updates and recovery | In development | B | D1 | feature/psyn-prototype: identity by content, versions told apart, load limits; profiling, updates and recovery to come (ruling of 1 Jan 2027, 14:33) | Old projects open with the right synth and sound; sample memory kept |
| CE-021 | Shared preset browser across engines | Partially implemented | B | D1 | CRAFTY Library (v1.21.0 source); other engines have their own lists | Old projects open with the right synth and sound; sample memory kept |
| CE-022 | Shared sample and wavetable management | Partially implemented | B | D1 | CRAFTY wavetable file index; related: TG-111 | Old projects open with the right synth and sound; sample memory kept |

## CE — File management

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| CE-023 | Unified System folder | Released | B | D1 (card layout) | v1.23.1, 31 Dec, step 4 on the Tracker. feature/milestone-3: old and new folders are both understood; docs/tasks/milestone-3.md | No file lost on the owner's card; old paths still read |
| CE-024 | Non-destructive SD-card migration utility | Released | B | D1 (card layout) | v1.23.1, 31 Dec, step 4 on the Tracker; power cuts emulated only. feature/milestone-3: preview, conflicts, copies only, way back; 739 power cuts | No file lost on the owner's card; old paths still read |
| CE-025 | Dual-pane file manager | Released | B | D1 (card layout) | v1.23.1, 31 Dec, step 3 on the Tracker. feature/milestone-3: two-pane screen, without the viewer (CE-031); docs/tasks/milestone-3.md | No file lost on the owner's card; old paths still read |
| CE-026 | Copy and move complete folders | Released | B | D1 (card layout) | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-3: survives a power cut after any sector (26,727 cuts), full card, failing card | No file lost on the owner's card; old paths still read |
| CE-027 | Rename and delete files safely | Released | B | D1 (card layout) | v1.23.1, 31 Dec, step 3 on the Tracker. feature/milestone-3: rename and new folder on the screen | No file lost on the owner's card; old paths still read |
| CE-028 | Progress indicators and cancellation | Released | B | D1 (card layout) | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-3: progress and Cancel at any step | No file lost on the owner's card; old paths still read |
| CE-029 | Subfolder browsing throughout firmware | Partially implemented | B | D1 (card layout) | effects, themes, fonts, DX7 banks; left: patch lists of the stock synths, CRAFTY folder; docs/tasks/release-1.23.0.md | No file lost on the owner's card; old paths still read |
| CE-030 | Project and instrument metadata-aware renaming | Released | B | D1 (card layout) | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-3: project and .pti names follow; the project file is exchanged whole | No file lost on the owner's card; old paths still read |
| CE-031 | JPEG and text-file viewer | Released | B | D1 (card layout) | v1.23.1, 31 Dec, step 3 on the Tracker. feature/mono-voices: View in the File Manager; without the one-time project.nfo display; not on the original Tracker; docs/tasks/milestone-5.md | No file lost on the owner's card; old paths still read |
| CE-032 | SD asset version checks | Partially implemented | B | D1 (card layout) | feature/milestone-10: says when the CRAFTY library on the card is older than the firmware. Effects, themes and fonts: not checked; docs/tasks/milestone-10.md | No file lost on the owner's card; old paths still read |
| CE-033 | Move help texts and fonts to SD | Deferred | B | D1 (card layout) | No meaningful benefit shown (ruling of 1 Jan 2027, 14:33) | No file lost on the owner's card; old paths still read |
| CE-034 | Improved large-folder sample browsing | Partially implemented | B | D1 (card layout) | Ours: 499 files in one list, instant re-opening (v1.20). CE: 8,192. Folder-name and failed-folder fixes ported to feature/ce-1.1-port | No file lost on the owner's card; old paths still read |
| CE-035 | On-demand effects discovery | Released | B | D1 (card layout) | Effects are looked for when the Sample Editor opens, up to 128, by name: in our source since v1.20 | No file lost on the owner's card; old paths still read |

## CE — Sample processing

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| CE-036 | Transient Shaper | Released | D |  | editor-fx-sdk/effects/transient_shaper.c, in our source since v1.20 | Effect runs on the unit; output matches Polyend's own build of it |
| CE-037 | Haas stereo widening | Released | D |  | editor-fx-sdk/effects/haas.c, in our source since v1.20 | Effect runs on the unit; output matches Polyend's own build of it |
| CE-038 | Sample Cross-Mod | Released | D | CE-043, CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: Polyend's effect; 9 checks on the computer pass | Effect runs on the unit; output matches Polyend's own build of it |
| CE-039 | Convolution Reverb | Released | D | CE-043, CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: Polyend's effect; tested with known rooms on the computer; speed on the unit unknown | Effect runs on the unit; output matches Polyend's own build of it |
| CE-040 | Speech Gen | Released | D | CE-044, CE-045, CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: Polyend's effect; the keyboard has no full stop or comma | Effect runs on the unit; output matches Polyend's own build of it |
| CE-041 | Save and recall effect presets | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: Polyend's file layout; a preset can keep files only for parameters 1 to 8 | Effect runs on the unit; output matches Polyend's own build of it |
| CE-042 | Automatic mono-to-stereo conversion | Released | D |  | 2c3ba3bb, in our source since v1.20; the undo fix 75b633f1 is on feature/ce-1.1-port | Effect runs on the unit; output matches Polyend's own build of it |
| CE-043 | Effect plugins supporting secondary audio files | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: second file up to 232 KB; other effects keep their full working memory | Effect runs on the unit; output matches Polyend's own build of it |
| CE-044 | Text entry for generator plugins | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: up to 64 characters | Effect runs on the unit; output matches Polyend's own build of it |
| CE-045 | Dynamic sample generation length | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2 | Effect runs on the unit; output matches Polyend's own build of it |
| CE-046 | Updated sample effect SDK | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: same calls as CE 1.1.1; present .ptfx files work unchanged | Effect runs on the unit; output matches Polyend's own build of it |

## CE — Sequencer

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| CE-047 | Project track count 4, 8, 12 or 16 | Released | E |  | v1.23.1, 31 Dec, step 9 on the Tracker. feature/track-count: the project file keeps its version; docs/tasks/milestone-6.md | Old projects unchanged; tests pass |
| CE-048 | Expanded chord inversions | Released | E |  | core/source/mtChordDefs.h is identical to CE 1.1.1 | Old projects unchanged; tests pass |
| CE-049 | MIDI Program Change pattern switching | Released | E |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2 (CE a10c1e50): off by default | Old projects unchanged; tests pass |
| CE-050 | Standalone instrument saving | Released | E |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2 (CE 1c9b5959): old file kept until the new one is complete | Old projects unchanged; tests pass |
| CE-051 | Clearer volume and microtiming lanes | Partially implemented | E |  | Listed as merged in the base we use; not yet confirmed on screen | Seen on the unit |
| CE-052 | Volume lane OFF/reset commands | Partially implemented | E |  | D5, feature/milestone-2: !OFF in the volume lane only. Polyend's change to V effects, Roll and Random Volume is not taken | Old projects unchanged; tests pass |
| CE-053 | Alternative note display formatting | Released | E |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-2: Original by default | Old projects unchanged; tests pass |
| CE-054 | Sequencer and Song Mode reliability fixes | Released | E |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1: 93 Polyend fixes, and D2: the pattern repeats when the next is not ready | Old projects unchanged; tests pass |
| CE-055 | Improved pattern and Fill operations | Released | E |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1: all of Polyend's fixes to fill, cursor and lists. Polyend added no further pattern operations | Old projects unchanged; tests pass |
| CE-056 | Improved external MIDI start handling | Released | E |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1: MIDI Start no longer writes to the card from the audio interrupt | Tests pass; a MIDI clock check by the owner when convenient |

## TG — Library and project management

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-001 | Favourite sample folders | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Places: 16 favourite folders in the Sample Loader; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-002 | Recently used samples | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Places: the 16 samples loaded last, opened in their folder; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-003 | Sample tags | Proposed | B |  |  | Agreed when approved |
| TG-004 | Automatic project backups | Computer-tested | B |  | Done by TG-170 and TG-171: back up after saving, timed backup, off by default; release/1.26.0 | Agreed when approved |
| TG-005 | Project snapshots | Computer-tested | B |  | release/1.24.0: File Manager, Shift + button 6; tested with power cuts at every sector, full and failing cards, 1,000 backups; docs/tasks/release-1.24.0.md | Agreed when approved |
| TG-006 | Project Collect All & Save | Computer-tested | B |  | Done by TG-160 and TG-176: Collect All & Save, ZIP; release/1.26.0 | Agreed when approved |
| TG-007 | Missing sample recovery | Computer-tested | B |  | Done by TG-157 and TG-164: Check Project and Relink Missing, also out of archives and backups; release/1.26.0 | Agreed when approved |
| TG-008 | Sample library duplicate detection | Proposed | B |  |  | Agreed when approved |
| TG-009 | Project notes | Proposed | B |  |  | Agreed when approved |
| TG-010 | SD-card health diagnostics | Proposed | B |  |  | Agreed when approved |

## TG — Break Lab

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-011 | Break Lab | Released | C | TG-011 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Break Lab: Sample Playback, Slice modes, More | Agreed when approved |
| TG-012 | Intelligent transient slicing | Released | C | TG-011 | v1.22.0, accepted 30 Dec; next, feature/milestone-4: the settings are kept with the project. Tested on made-up breaks only | Agreed when approved |
| TG-013 | Beat-grid slicing | Computer-tested | C | TG-011 | feature/v1.26.0: up to 64 slices for each instrument, in a file beside the patterns, each bound to its own instrument file; a project is not saved without them unnoticed; older firmware plays the first 48; docs/tasks/review-package-2027-01-01b.md | Agreed when approved |
| TG-014 | Drum classification | Hardware-verified | C | TG-011 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. release/1.24.0: compares a break's slices with each other; 99 % of slices right on made-up breaks, no real break tried; docs/tasks/release-1.24.0.md | Agreed when approved |
| TG-015 | Slice colours | Hardware-verified | C | TG-011 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/milestone-10: coloured markers in Break Lab; docs/tasks/milestone-10.md | Agreed when approved |
| TG-016 | Slice lock | Released | C | TG-011 | v1.22.0, accepted 30 Dec; next, feature/milestone-4: lock is kept with the project | Agreed when approved |
| TG-017 | Slice reverse | Released | C | TG-011 | v1.22.0, accepted 30 Dec; next, feature/milestone-4: kept with the project. Written into the sound by Save New | Agreed when approved |
| TG-018 | Individual slice pitch | Released | C | TG-011 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-9: Break Lab, page 5; docs/tasks/milestone-9.md | Agreed when approved |
| TG-019 | Individual slice gain | Released | C | TG-011 | v1.22.0, accepted 30 Dec; next, feature/milestone-4: kept with the project. -24 to +12 dB, written into the sound by Save New | Agreed when approved |
| TG-020 | Individual slice envelopes | Released | C | TG-011 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-9: Break Lab, page 5, attack and decay; docs/tasks/milestone-9.md | Agreed when approved |
| TG-021 | Slice crossfades | Released | C | TG-011 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Only at joins next to a changed slice; the next hit is never touched | Agreed when approved |
| TG-022 | Breakbeat rearranger | Released | C | TG-011 | v1.23.1, 31 Dec, step 7 on the Tracker. feature/milestone-8: Cut Up; docs/tasks/milestone-8.md | Agreed when approved |
| TG-023 | Ghost-note generator | Released | C | TG-011 | v1.23.1, 31 Dec, step 7 on the Tracker. feature/milestone-8: Ghost Notes; docs/tasks/milestone-8.md | Agreed when approved |
| TG-024 | Drum roll generator | Released | C | TG-011 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. The Roll tool of feature/milestone-4 (TG-080); docs/tasks/milestone-8.md | Agreed when approved |
| TG-025 | Breakbeat layering | Hardware-verified | C | TG-011 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/milestone-10: Break Lab page 6, the hits of another instrument under the same drums, any level; docs/tasks/milestone-10.md. feature/v1.27.0: Replace, the other hit instead of the break's own, computer-tested | Agreed when approved |
| TG-026 | Groove extraction | Released | C | TG-011 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-3: timing of each 1/16, mean over all bars; Break Lab page 3 | Agreed when approved |
| TG-027 | Groove application | Released | C | TG-011 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-3: one track or all, 0 to 100 %, undo; not saved to the card (TG-074) | Agreed when approved |
| TG-028 | Break-to-pattern | Released | C | TG-011 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Exact (micro-move) or 1/16; existing notes stay; Pattern undo | Agreed when approved |
| TG-029 | Pattern-to-break | Computer-tested | C | TG-011 | feature/v1.25.0 6d7bdf54: Render & Slice: render, load, find the hits; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-030 | Breakbeat templates | Hardware-verified | C | TG-011 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. release/1.24.0: 8 beats in Break Lab, every second take with a fill; docs/tasks/release-1.24.0.md | Agreed when approved |

## TG — Vintage sampling

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-031 | Akai-inspired timestretch | Released | D |  | Akaizer effect, play mode and K/Y step commands (v1.20). TWP-085 (31 Dec): the effect swapped left and right in stereo samples; corrected in release/1.23.0, for review; docs/tasks/release-1.23.0.md | Agreed when approved |
| TG-032 | Vintage cycle stretch | Released | D |  | Akaizer cycle length and frequency (v1.20) | Agreed when approved |
| TG-033 | Stretch by BPM | Released | D |  | In the published firmware: Loop BPM in the Akaizer play mode, Loop BPM and Fit Bars in the Sample Editor's Akaizer | Agreed when approved |
| TG-034 | Stretch by bars | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Akaizer: Fit Bars | Agreed when approved |
| TG-035 | Stretch amount | Released | D |  | Akaizer stretch 25 to 2000 % (v1.20) | Agreed when approved |
| TG-036 | Grain-size control | Released | D |  | Akaizer cycle length 20 to 2000 samples (v1.20) | Agreed when approved |
| TG-037 | Amiga-style resampling | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. amiga_sampler.ptfx | Agreed when approved |
| TG-038 | 8-bit processing | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. eight_bit.ptfx | Agreed when approved |
| TG-039 | 12-bit sampler processing | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. sampler_12bit.ptfx | Agreed when approved |
| TG-040 | Variable-rate resampling | Computer-tested | D |  | feature/v1.26.0: effect variable_rate.ptfx, a sampling rate that moves; docs/guide/Variable_Rate.md on the branch | Agreed when approved |
| TG-041 | Vintage input saturation | Released | D |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Tape Machine, Drive; docs/tasks/milestone-8.md | Agreed when approved |
| TG-042 | Sample pitch correction | Hardware-verified | D |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/milestone-10: Shift + Finetune in Instrument Parameters; docs/tasks/milestone-10.md | Agreed when approved |
| TG-043 | Automatic root-note detection | Hardware-verified | D |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/milestone-10: the same button finds the note; docs/tasks/milestone-10.md | Agreed when approved |
| TG-044 | Sample tempo detection | Released | D |  | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Akaizer Loop BPM Auto, and Break Lab | Agreed when approved |
| TG-045 | Offline tape processor | Released | D |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Tape Machine; docs/tasks/milestone-8.md | Agreed when approved |

## TG — Offline DSP plugins

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-046 | Drum Bus | Released | D | CE-046 | v1.23.1, 31 Dec; step 12 on the Tracker tried this or the other of Reese Builder and Drum Bus, not noted which. feature/milestone-8: Drum Bus; docs/tasks/milestone-8.md | Agreed when approved |
| TG-047 | Break Enhancer | Computer-tested | D | CE-046 | feature/v1.25.0 6d7bdf54: Break Enhancer effect: kick, snare, ghosts, hats, ring; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-048 | Parallel Compressor | Computer-tested | D | CE-046 | First version tried on the Tracker with v1.24.0, 1 Jan 2027: works, too little effect. feature/v1.25.0: rebuilt, +3.3 dB louder on a test break instead of -0.2; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-049 | Multiband Saturator | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Multiband Drive; docs/tasks/milestone-8.md | Agreed when approved |
| TG-050 | Reese Builder | Released | D | CE-046 | v1.23.1, 31 Dec; step 12 on the Tracker tried this or the other of Reese Builder and Drum Bus, not noted which. feature/milestone-8: Reese Builder; docs/tasks/milestone-8.md | Agreed when approved |
| TG-051 | Sub Generator | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: 808 and Sub; docs/tasks/milestone-8.md | Agreed when approved |
| TG-052 | 808 Generator | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: 808 and Sub; docs/tasks/milestone-8.md | Agreed when approved |
| TG-053 | FM Percussion Generator | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: FM Percussion; docs/tasks/milestone-8.md | Agreed when approved |
| TG-054 | Rave Chord Generator | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Rave Stab; docs/tasks/milestone-8.md | Agreed when approved |
| TG-055 | Wavetable Generator | Hardware-verified | D | CE-046 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: Wavetable Maker; docs/tasks/creative-additions.md | Agreed when approved |
| TG-056 | Wavetable Morph | Computer-tested | D | CE-046 | feature/v1.25.0 6d7bdf54: Wavetable Morph effect: two files; Wavetable Maker: built-in waves; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-057 | Spectral Freeze | Hardware-verified | D | CE-046 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: Spectral Freeze; docs/tasks/creative-additions.md | Agreed when approved |
| TG-058 | Granular Cloud | Hardware-verified | D | CE-046 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: Granular Cloud; docs/tasks/creative-additions.md | Agreed when approved |
| TG-059 | Frequency Shifter | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Frequency Shifter; docs/tasks/milestone-8.md | Agreed when approved |
| TG-060 | Resonator Bank | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Resonator Bank; docs/tasks/milestone-8.md | Agreed when approved |
| TG-061 | Stereo Mid/Side | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Mid Side; docs/tasks/milestone-8.md | Agreed when approved |
| TG-062 | Tape Stop | Released | D | CE-046 | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: Tape Stop; docs/tasks/milestone-8.md | Agreed when approved |
| TG-063 | Reverse Reverb | Hardware-verified | D | CE-046 | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: Reverse Reverb; docs/tasks/creative-additions.md | Agreed when approved |
| TG-064 | Loop Crossfade | Released | D | CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Loop Crossfade in the Sample Editor | Agreed when approved |
| TG-065 | Batch Normalisation | Released | D | CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Sample Loader: several WAV files selected, Import becomes Normalise; copies only | Agreed when approved |
| TG-066 | De-click | Released | D | CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. De-click in the Sample Editor | Agreed when approved |
| TG-067 | DC Offset Removal | Released | D | CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. DC Remove in the Sample Editor | Agreed when approved |
| TG-068 | Sample Tail Trimmer | Released | D | CE-046 | v1.22.0, accepted on the Tracker+ 30 Dec; feature/milestone-1; tests on the computer pass. Trim Tail in the Sample Editor | Agreed when approved |

## TG — Sequencer

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-069 | Per-track pattern length | Released | E |  | v1.23.1, 31 Dec, step 8 on the Tracker. feature/milestone-4: 1 step up to the pattern's length; older firmware plays track 1's length and can lose it when it saves | Agreed when approved |
| TG-070 | Polymetric sequencing | Released | E |  | v1.23.1, 31 Dec, step 8 on the Tracker. feature/milestone-4: tracks go round on their own; the pattern ends with track 1 | Agreed when approved |
| TG-071 | Rotate selected notes or tracks | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: Pattern Tools, Rotate | Agreed when approved |
| TG-072 | Shift selected notes in time | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: Pattern Tools, Shift Time, 1/48 of a step, no note lost | Agreed when approved |
| TG-073 | Per-track groove | Released | E |  | v1.23.1, 31 Dec, step 7 on the Tracker. feature/milestone-8: Groove on the selected tracks; docs/tasks/milestone-8.md | Agreed when approved |
| TG-074 | Custom groove templates | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-8: four grooves of your own on the card; docs/tasks/milestone-8.md | Agreed when approved |
| TG-075 | Humanise with percentage control | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: Pattern Tools, Humanise. Notes can only be played later than their step | Agreed when approved |
| TG-076 | Pattern variation generator | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: Mutate, Take gives another variation | Agreed when approved |
| TG-077 | Pattern mutation with parameter locks | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: Mutate, Notes, Rhythm, Volume and Effects can be locked | Agreed when approved |
| TG-078 | Conditional note triggering expansion | Computer-tested | E |  | v1.25.0: Pattern Tools, Conditions, with the sequencer's own Chance. feature/v1.26.0: first time, turn of 3 to 8, the track to the left | Agreed when approved |
| TG-079 | Advanced ratchets and retriggers | Hardware-verified | E |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: Ratchets in Pattern Tools; docs/tasks/creative-additions.md | Agreed when approved |
| TG-080 | Accelerating and decelerating rolls | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: Pattern Tools, Roll, from 1 hit in 4 steps to 16 in a step | Agreed when approved |
| TG-081 | Random slice selection | Hardware-verified | E |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: Random Slices in Pattern Tools, written into the pattern, not new on every pass; docs/tasks/creative-additions.md | Agreed when approved |
| TG-082 | Weighted slice probabilities | Hardware-verified | E |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. feature/creative-effects: As played and Near in Random Slices; docs/tasks/creative-additions.md | Agreed when approved |
| TG-083 | Per-step synth preset selection | Proposed | E |  |  | Agreed when approved |
| TG-084 | Per-track MIDI input filtering | Proposed | E |  |  | Agreed when approved |
| TG-085 | Pattern morphing | Released | E |  | v1.23.1, 31 Dec, step 7 on the Tracker. feature/milestone-8: Morph; docs/tasks/milestone-8.md | Agreed when approved |
| TG-086 | Pattern snapshots | Computer-tested | E |  | feature/v1.25.0 6d7bdf54: Pattern Tools, Snapshots: eight, with the project; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-087 | Multiple clipboard slots | Computer-tested | E |  | feature/v1.25.0 6d7bdf54: Pattern Tools, Clips: eight, for all projects; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-088 | Extended pattern undo history | Computer-tested | E |  | feature/v1.25.0: packed history, 80 to 250 steps in the memory of 20; docs/tasks/release-1.25.0.md | Agreed when approved |

## TG — Song Mode

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-089 | Song section names — Intro, Drop, Breakdown, Outro | Released | E |  | Song sections with names (v1.20) | Agreed when approved |
| TG-090 | Loop selected Song Mode range | Released | E |  | Loop Selection (v1.20) | Agreed when approved |
| TG-091 | Loop individual song sections | Released | E |  | Loop Section (v1.20) | Agreed when approved |
| TG-092 | Pattern repeat counts | Computer-tested | E |  | feature/v1.25.0 6d7bdf54: Song tools: Repeat Less, Repeat More, as slots in a row; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-093 | Section copy and duplicate | Released | E |  | v1.23.1, 31 Dec, step 9 on the Tracker. feature/milestone-4: copies a whole section; single blocks since v1.20 | Agreed when approved |
| TG-094 | Move complete song sections | Released | E |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-4: a section changes places with its neighbour, also while the song plays | Agreed when approved |
| TG-095 | Colour-coded arrangements | Released | E |  | Block colours (v1.20) | Agreed when approved |
| TG-096 | Arrangement markers | Released | E |  | Covered by the named song sections in the published firmware: 32, shown and looped in Song | Agreed when approved |
| TG-097 | Multiple arrangements within one project | Proposed | E |  |  | Agreed when approved |
| TG-098 | Queue next song section | Released | E |  | Jump to another section at the end of the pattern (v1.20) | Agreed when approved |
| TG-099 | Performance scene snapshots | Computer-tested | E |  | feature/v1.26.0: eight scenes of the Performance screen, Shift + pads 1 to 8; docs/guide/Ducking_and_Snapshots.md on the branch | Agreed when approved |
| TG-100 | Record live performance into arrangement | Proposed | E |  |  | Agreed when approved |
| TG-101 | Export individual arrangement sections | Computer-tested | E |  | feature/v1.26.0: Export, Part of Song; docs/tasks/checkpoint-2027-01-01.md | Agreed when approved |
| TG-102 | Export stems by song section | Computer-tested | E |  | feature/v1.26.0: Export, Part of Song, with Song Stems; docs/tasks/checkpoint-2027-01-01.md | Agreed when approved |

## TG — Synth workflow

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-103 | Universal synth Mutate | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Shift + Random: every synth; CRAFTY has its own page; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-104 | Synth preset favourites | Released | B |  | v1.23.1, 31 Dec, step 11 on the Tracker. With TG-156: favourites in every built-in synth (release/1.23.0); plugin synths with their host | Agreed when approved |
| TG-105 | Preset categories | Computer-tested | B |  | feature/v1.25.0: ten kinds by name, every synth, Shift + Insert; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-106 | Preset search | Computer-tested | B |  | v1.24.0 on the Tracker, 1 Jan 2027: FAILED, the pads could not type (TWP-091); repaired in fix/1.24.0-search-pads e1971780. release/1.24.0: Search in the CRAFTY library, any number of results in pages; other synths: not yet; docs/tasks/release-1.24.0.md | Agreed when approved |
| TG-107 | Previous/next preset shortcuts | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Shift + Left, Right in the patch editor; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-108 | Preset A/B comparison | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Shift + Init, Shift + Save in the patch editor; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-109 | Preset morphing | Computer-tested | B |  | feature/v1.26.0: Shift + Save As in Edit Patch, between A and B; continuous also between two presets of CRAFTY, SUB, SUB2, JUNO, REESE; lists and DX7 voices change over in the middle | Agreed when approved |
| TG-110 | Synth macro performance snapshots | Computer-tested | B |  | feature/v1.26.0: the mixer snapshots keep the 18 macros too; Brings: Mixer, All or Macros; with fade | Agreed when approved |
| TG-111 | Shared wavetable browser | Released | B |  | v1.23.1, 31 Dec; computer-tested, no step of its own on the Tracker. feature/milestone-9: Folder, File, Status; TWP-078 and TWP-079 fixed; docs/tasks/milestone-9.md | Agreed when approved |
| TG-112 | Wavetable waveform preview | Computer-tested | B |  | feature/v1.25.0: the wave that plays, as the oscillator reads it; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-113 | Wavetable position visualisation | Computer-tested | B |  | feature/v1.25.0: its place among the waves of the table; docs/tasks/release-1.25.0.md | Agreed when approved |
| TG-114 | Modulation matrix overview | Computer-tested | B |  | feature/v1.27.0 ceda69cc: Edit Patch, Shift + button 6: everything that moves something in one list, every synth but PERC; docs/guide/Modulation_matrix.md on the branch | Agreed when approved |
| TG-115 | Graphical envelope editing | Partially implemented | B |  | feature/v1.26.0: the envelope is drawn and moves with its knobs, every synth, and shows the value that is heard, preset included; drawing it by hand is not there | Agreed when approved |
| TG-116 | Graphical filter response | Computer-tested | B |  | feature/v1.26.0: on Cutoff, Resonance and CRAFTY's Morph; shows the knobs, not decibels | Agreed when approved |
| TG-117 | Filter spectrum analyser | Proposed | B |  |  | Agreed when approved |
| TG-118 | Oscillator waveform display | Proposed | B |  |  | Agreed when approved |
| TG-119 | Synth voice freeze and resample | Computer-tested | B |  | release/1.26.0 cc2da8d7: Freeze and Unfreeze; the sound and its wavetables are kept in the project and its archives first, the sample is known by a checksum of its audio, Unfreeze asks before it replaces later edits; a failed copy of a frozen file fails the save and keeps the old files; docs/tasks/release-1.26.0.md | Agreed when approved |
| TG-120 | Automatic multisample generation | Partially implemented | B |  | feature/v1.27.0 ceda69cc: up to 16 samples by key and velocity, Auto Map, drawn keyboard, recording a synthesiser over MIDI by itself (trim, root, loops, names, zones), saved, loaded and duplicated as a folder; computer-tested. Left: recording the Tracker's own synths; docs/guide/Multisamples.md on the branch | Agreed when approved |

## TG — Mixer and mastering

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-121 | Master parametric EQ | Partially implemented | D | CPU measured first | feature/v1.26.0: the five-band Master EQ of the audio chip can be put into exports in software, off by default; a parametric EQ while playing is not there: about 1 % by count, needs about 400 B of ITC | Agreed when approved |
| TG-122 | Per-track EQ | Proposed | D | CPU measured first | Cost study: docs/tasks/review-package-2027-01-01.md, section 7. Three bands on all parts about 5 to 7 % by count | Agreed when approved |
| TG-123 | Master tape saturation | Proposed | D | CPU measured first |  | Agreed when approved |
| TG-124 | Master soft clipper | Released | D | CPU measured first | Stock function: Master, Saturation, Soft Clip | Agreed when approved |
| TG-125 | Improved master compressor | Proposed | D | CPU measured first |  | Agreed when approved |
| TG-126 | Sidechain ducking | Computer-tested | D | CPU measured first | feature/v1.26.0: Master, Shift + Limiter; off by default, sound then the same; docs/tasks/checkpoint-2027-01-01.md | Agreed when approved |
| TG-127 | Kick-triggered bass ducking | Computer-tested | D | CPU measured first | feature/v1.26.0: one instrument on the track can be the trigger; docs/tasks/checkpoint-2027-01-01.md | Agreed when approved |
| TG-128 | Mixer peak hold | Proposed | D | CPU measured first |  | Agreed when approved |
| TG-129 | RMS metering | Released | D | CPU measured first | The mixer's meters show RMS (stock function) | Agreed when approved |
| TG-130 | Spectrum analyser | Proposed | D | CPU measured first |  | Agreed when approved |
| TG-131 | Stereo correlation meter | Proposed | D | CPU measured first |  | Agreed when approved |
| TG-132 | Mixer gain reset | Released | D | CPU measured first | Hold a track button and press Delete: back to the default level (stock function) | Agreed when approved |
| TG-133 | Mixer snapshots | Computer-tested | D | CPU measured first | feature/v1.26.0: Master, Shift + EQ: eight, now, at the bar or the pattern, with fade, with or without the synths' macros | Agreed when approved |
| TG-134 | Track freeze | Proposed | D | CPU measured first |  | Agreed when approved |
| TG-135 | Bounce tracks to sample | Computer-tested | D | CPU measured first | feature/v1.26.0: Render Selection, Sound: No Master, for Render, Load and Slice; docs/guide/Freeze.md on the branch | Agreed when approved |

## TG — POLAR interface

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-136 | Consistent POLAR theme | Proposed | B |  |  | Agreed when approved |
| TG-137 | Clearer selected-step highlighting | Proposed | B |  |  | Agreed when approved |
| TG-138 | Colour-coded instrument types | Proposed | B |  |  | Agreed when approved |
| TG-139 | Improved waveform visualisation | Proposed | B |  |  | Agreed when approved |
| TG-140 | Consistent filter and EQ spectrum design | Proposed | B |  |  | Agreed when approved |
| TG-141 | Context-sensitive help | Proposed | B |  |  | Agreed when approved |
| TG-142 | Built-in tips and shortcuts | Proposed | B |  |  | Agreed when approved |
| TG-143 | Searchable help files | Proposed | B |  |  | Agreed when approved |
| TG-144 | Customisable status bar | Proposed | B |  |  | Agreed when approved |
| TG-145 | Optional CPU and memory display | Proposed | B |  |  | Agreed when approved |
| TG-146 | High-contrast accessibility mode | Proposed | B |  |  | Agreed when approved |
| TG-147 | User-configurable shortcut assignments | Proposed | B |  |  | Agreed when approved |

## TG — Audio timing and visual synchronisation

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-148 | Plugin Delay Compensation (PDC) | Proposed | A, F | CE-004 |  | Roadmap notes on TG-148 to TG-151 |
| TG-149 | Visual Delay Compensation (VDC) | Proposed | A, F | CE-004 |  | Roadmap notes on TG-148 to TG-151 |
| TG-150 | Low-latency performance mode | Proposed | A, F | CE-004 |  | Roadmap notes on TG-148 to TG-151 |
| TG-151 | Timing diagnostics and DSP-Lab validation | Proposed | A, F | CE-004 |  | Roadmap notes on TG-148 to TG-151 |

## Synth audition workflow

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-152 | NOTE octave and root-key shortcuts in Synth Editor | Proposed | B |  |  | Agreed when approved |

## Added after the roadmap

| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |
|---|---|---|---|---|---|---|
| TG-153 | CRAFTY library of 2,048 original presets (Jamie, 30 Dec 2026, 23:21) | Released | B |  | v1.23.1, 31 Dec, step 10 on the Tracker. feature/milestone-9: 13 new banks, the first ten unchanged; chosen by measurement, not by ear; docs/tasks/milestone-9.md | The first 512 keep their IDs and sound; every new one passes the same quality checks |
| TG-154 | Impulse response library for Convolution Reverb (Jamie, 30 Dec 2026, 23:21) | Released | D |  | v1.23.1, 31 Dec, step 12 on the Tracker. feature/milestone-9: 53 files, calculated; new effect Long Reverb for the long ones; docs/tasks/milestone-9.md | Original or suitably licensed WAV files in folders; each loads and sounds as named |
| TG-155 | Break Lab: vintage timestretch and processing of single slices (Jamie, 30 Dec 2026, 23:21) | Released | C |  | v1.23.1, 31 Dec, step 6 on the Tracker. feature/milestone-9: percent, note values, Keep Time, undo; docs/tasks/milestone-9.md | Percent and musical length, audition, reset; the original sample is never changed |
| TG-156 | One browser for presets and wavetables of all synths (Jamie, 30 Dec 2026, 23:21) | Released | B |  | v1.23.1, 31 Dec, step 11 on the Tracker. release/1.23.0: every built-in synth: one click one item, waiting, favourites, wheel over favourites only; plugin synths get it with their host; docs/tasks/release-1.23.0.md | One click one item, SHIFT ten, favourites, categories, loading waits while you turn |
| TG-157 | Project dependency scanner, read-only, one project (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | release/1.24.0 2ab5e127: Project Tools: Check Project; report in Project Reports; docs/tasks/project-archive.md | Spec 2.1: old and Twisted projects, embedded and external files, streamed audio, wavetables, engines; nothing opened or resaved |
| TG-158 | Scan of all projects on the card (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/project-archive: Project Tools: Check All; walks only Projects, never the sample library; docs/tasks/project-archive.md | Spec 2.1: progress and cancel; bounded memory on a card of about 600 GB |
| TG-159 | Project integrity and portability report (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/project-archive: In the report; damage inside a project's own files only partly visible, their checksums are 0 on the Tracker+; docs/tasks/project-archive.md | Spec 2.1: missing, damaged, incomplete, unreadable and incompatible parts, in plain words |
| TG-160 | Collect All & Save (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | release/1.24.0 2ab5e127: Project Tools: Collect All & Save; docs/tasks/project-archive.md | Spec 2.2: a self-contained copy with only what the project needs; the original and its files unchanged |
| TG-161 | Versioned archive manifest with sizes and checksums (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | release/1.24.0 2ab5e127: archive.txt, format 1, CRC-32; docs/tasks/project-archive.md | Spec 2.6: identity, firmware, dependencies, relative paths, sizes, checksums, plugins, format version |
| TG-162 | Restore a project from its archive, on this or another card (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | release/1.24.0 2ab5e127: Project Tools: Restore; never overwrites; patches get the numbers of the new card; docs/tasks/project-archive.md | Spec 2.6: nothing is overwritten silently; conflicts, full card, damaged archive and power cuts are safe |
| TG-163 | Verify Archive (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | release/1.24.0 2ab5e127: Project Tools: Verify Archive; docs/tasks/project-archive.md | Spec 2.5, 2.7: every byte against the manifest |
| TG-164 | Relink missing files (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/v1.25.0: also out of archives and backups, and the right one of several of the same name; lost DX7 voices and banks come from the project itself (TG-177); docs/tasks/release-1.25.0.md | Spec 2.1: only when the owner asks |
| TG-165 | Dependency registry: each engine or plugin declares what it needs (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | release/1.24.0 2ab5e127: core/synth/engines/ProjectEngines.cpp: one entry per engine; plugins not yet; docs/tasks/project-archive.md | Spec 2.3: a new engine needs one entry, not a new archive system |
| TG-166 | Plugin identity, version and checksum in the archive; the plugin itself where its licence allows (Jamie, 31 Dec 2026, 14:12) | Partially implemented | B |  | feature/psyn-prototype 21d8f648: name, size and checksum in the project and its archive; the plugin file itself is not copied (licence); docs/tasks/psyn-prototype.md | Spec 2.3 |
| TG-167 | Restoring projects with missing or other plugin versions (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/psyn-prototype 21d8f648: missing, other version, other plugin under the name: told, patch kept; docs/tasks/psyn-prototype.md | Spec 2.3: patch kept, no silent substitute, no overwritten plugin |
| TG-168 | Detecting what changed since the last archive or backup (Jamie, 31 Dec 2026, 14:12) | Hardware-verified | B |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. release/1.24.0 2ab5e127: sizes and CRC-32 against the last backup, by file; docs/tasks/project-archive.md | Spec 2.4: added, edited, removed and replaced parts |
| TG-169 | Incremental backups that keep earlier versions (Jamie, 31 Dec 2026, 14:12) | Hardware-verified | B |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. release/1.24.0 2ab5e127: Back Up Project: each file is stored once, every version stays; docs/tasks/project-archive.md | Spec 2.4, 2.5: only changed files are written |
| TG-170 | Backup on Save (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Back up after saving, off by default, never while it plays; docs/tasks/release-1.25.0.md | Spec 2.5: optional; no loss of audio or long stalls |
| TG-171 | Timed backups (5, 10, 15, 30 minutes) (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Timed backup, off by default, waits for playback to stop; docs/tasks/release-1.25.0.md | Spec 2.5: waits for playback to stop if it can't be done safely |
| TG-172 | Backup history, retention and storage usage (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: History & Size; Delete Older by hand only; nothing is deleted by itself; docs/tasks/release-1.25.0.md | Spec 2.5 |
| TG-173 | Restoring an earlier version from the history (Jamie, 31 Dec 2026, 14:12) | Hardware-verified | B |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. release/1.24.0 2ab5e127: highlight a numbered list in Project Backups, Restore Backup; docs/tasks/project-archive.md | Spec 2.5 |
| TG-174 | Batch backup and batch archive of several projects (Jamie, 31 Dec 2026, 14:12) | Hardware-verified | B |  | v1.24.0 2ab5e127 on the Tracker, 1 Jan 2027. release/1.24.0 2ab5e127: Back Up All Projects, Collect All Projects for a folder; docs/tasks/project-archive.md | Spec 2.5, priority 8 |
| TG-175 | Same-card backups clearly told apart from independent ones (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/v1.25.0 6d7bdf54: Each backup says that it is on this card; docs/tasks/release-1.25.0.md | Spec 2.5 |
| TG-176 | ZIP archives: study, then creation and extraction if practical (Jamie, 31 Dec 2026, 14:12) | Computer-tested | B |  | feature/v1.25.0: make, verify, unpack; any computer's ZIP; docs/tasks/zip-archive-study.md | Spec 2.6: streamed, never whole in memory |
| TG-177 | Projects keep their DX7 voices and CRAFTY user banks by content, not by place (Jamie, 31 Dec 2026, 14:12 (spec 2.3: never silently change the sound)) | Computer-tested | B |  | release/1.24.0 2ab5e127: patterns/twistedSounds keeps DX7 voices, CRAFTY banks and presets by content; docs/tasks/project-archive.md | Found while building the scanner: a bank added to the card changes older projects |
| TG-178 | Clean-card acceptance test of a complete archive (Jamie, 31 Dec 2026, 14:12) | Computer-tested | F |  | release/1.24.0 2ab5e127: Clean card, emulated: CRAFTY and DX7 the same to the bit; the Tracker is still to come; docs/tasks/project-archive.md | Spec 2.8: restored on a card without the sample library, loads and sounds the same |
| TG-179 | Safe Boot, and recovery from starts that fail (Jamie, 31 Dec 2026, 15:03) | Partially implemented | F |  | v1.23.1: by hand with Shift works on the Tracker (31 Dec); by itself after failed starts only tested on the computer; docs/tasks/twp-086-start-freeze.md | Shift at the start, or two failed starts: the last project isn't opened by itself; nothing on the card is changed or deleted |
| TG-180 | Names for backups (Jamie, 1 Jan 2027, 13:25) | Computer-tested | B |  | feature/v1.25.0: names beside the numbers; named backups stay; docs/tasks/release-1.25.0.md | A backup can be given a name that is shown in its history |
| TG-181 | A missing wavetable stays visible (Jamie, 1 Jan 2027, 13:25) | Computer-tested | B |  | feature/v1.25.0: grey, marked, and a message each time the part is opened; docs/tasks/release-1.25.0.md | Warning every time the patch is opened; the name marked and greyed until the file is back or another one is chosen |
| TG-182 | Auto preview in the sample browser (Jamie, 1 Jan 2027, 13:33) | Computer-tested | B |  | feature/v1.25.0 2fa961a1: Shift + Preview in the Sample Loader; docs/tasks/release-1.25.0.md | The sample that the list rests on plays by itself; can be switched off |
