# Twisted Tracker — Master Development Roadmap

Recovered from the owner's ChatGPT Development Ideas Register on 29 December 2026. Source: https://chatgpt.com/space/page_b8ca72d4c9e8819192eb453fce3d5645

This snapshot preserves all 208 numbered ideas (CE-001–CE-056 and TG-001–TG-152), their original descriptions and statuses. Proposed entries are not automatically approved to implement. The owner has prioritised CE 1.1.0 integration and continuous progress through approved workstreams, with targeted owner testing. Verify implementation status against actual source before updating the register. This documentation branch is a reference, not a firmware baseline.

Created 15 December 2026 from the CE 1.1.0 video review in the Polyend Tracker project. This is a parked ideas register, not authorisation to implement. All entries start as Proposed / needs assessment; some may already exist or overlap. Preserve IDs and update status only on verified evidence. Owner selects ideas; ChatGPT independently reviews; Claude implements. Existing firmware, project compatibility, sound quality, sample capacity and recovery are protected.

# Roadmap

- Phase 3A: upstream comparison, pin release, identify overlap and compatibility.

- Phase 3B: performance, file management, migration, fixes, plugin host.

- Phase 3C: protect engines and presets; assess .psyn and shared browsing.

- Phase 4: Break Lab, vintage sampling, offline DSP.

- Phase 5: advanced sequencer and Song Mode.

- Phase 6: further synths, mixing, mastering and SONIC-VAULT integration.

# Top ten priorities

1. CE performance improvements

2. .psyn support

3. Break Lab

4. Vintage timestretch

5. Improved file management

6. Pattern Mutate

7. Groove extraction

8. Advanced Song Mode

9. Universal Synth Mutate

10. Track freezing

# CE — Performance

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| CE-001 | Faster display rendering | Critical | Proposed |
| CE-002 | Audio engine CPU improvements | Critical | Proposed |
| CE-003 | Single-voice mono sample playback | Critical | Proposed |
| CE-004 | Reduced audio output latency | High | Proposed |
| CE-005 | New synthesiser processing optimisations | Critical | Proposed |
| CE-006 | Memory allocation improvements | High | Proposed |
| CE-007 | Faster sample and project loading | High | Proposed |
| CE-008 | Compare upstream changes against existing optimisations | Critical | Proposed |

# CE — Synth plugin ecosystem

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| CE-009 | Integrate .psyn plugin host | Critical | Proposed |
| CE-010 | Investigate CRAFTY .psyn port | Critical | Proposed |
| CE-011 | Port SUB2 | High | Proposed |
| CE-012 | Port REESE | High | Proposed |
| CE-013 | Port JUNO | High | Proposed |
| CE-014 | Port existing FM and digital engines | High | Proposed |
| CE-015 | Support PHZ phase-distortion synthesis | High | Proposed |
| CE-016 | Support OXIDE sample-based synthesis | High | Proposed |
| CE-017 | Synth plugin version management | High | Proposed |
| CE-018 | Detect missing synth plugins on project open | Critical | Proposed |
| CE-019 | Plugin compatibility and CPU profiling tools | High | Proposed |
| CE-020 | Independent plugin updates and recovery | High | Proposed |
| CE-021 | Shared preset browser across engines | High | Proposed |
| CE-022 | Shared sample and wavetable management | High | Proposed |

# CE — File management

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| CE-023 | Unified System folder | Critical | Proposed |
| CE-024 | Non-destructive SD-card migration utility | Critical | Proposed |
| CE-025 | Dual-pane file manager | High | Proposed |
| CE-026 | Copy and move complete folders | High | Proposed |
| CE-027 | Rename and delete files safely | High | Proposed |
| CE-028 | Progress indicators and cancellation | High | Proposed |
| CE-029 | Subfolder browsing throughout firmware | High | Proposed |
| CE-030 | Project and instrument metadata-aware renaming | High | Proposed |
| CE-031 | JPEG and text-file viewer | Medium | Proposed |
| CE-032 | SD asset version checks | High | Proposed |
| CE-033 | Move help texts and fonts to SD | High | Proposed |
| CE-034 | Improved large-folder sample browsing | High | Proposed |
| CE-035 | On-demand effects discovery | High | Proposed |

# CE — Sample processing

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| CE-036 | Transient Shaper | Not ranked | Proposed |
| CE-037 | Haas stereo widening | Not ranked | Proposed |
| CE-038 | Sample Cross-Mod | Not ranked | Proposed |
| CE-039 | Convolution Reverb | Not ranked | Proposed |
| CE-040 | Speech Gen | Not ranked | Proposed |
| CE-041 | Save and recall effect presets | Not ranked | Proposed |
| CE-042 | Automatic mono-to-stereo conversion | Not ranked | Proposed |
| CE-043 | Effect plugins supporting secondary audio files | Not ranked | Proposed |
| CE-044 | Text entry for generator plugins | Not ranked | Proposed |
| CE-045 | Dynamic sample generation length | Not ranked | Proposed |
| CE-046 | Updated sample effect SDK | Not ranked | Proposed |

# CE — Sequencer

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| CE-047 | Project track count 4, 8, 12 or 16 | Not ranked | Proposed |
| CE-048 | Expanded chord inversions | Not ranked | Proposed |
| CE-049 | MIDI Program Change pattern switching | Not ranked | Proposed |
| CE-050 | Standalone instrument saving | Not ranked | Proposed |
| CE-051 | Clearer volume and microtiming lanes | Not ranked | Proposed |
| CE-052 | Volume lane OFF/reset commands | Not ranked | Proposed |
| CE-053 | Alternative note display formatting | Not ranked | Proposed |
| CE-054 | Sequencer and Song Mode reliability fixes | Not ranked | Proposed |
| CE-055 | Improved pattern and Fill operations | Not ranked | Proposed |
| CE-056 | Improved external MIDI start handling | Not ranked | Proposed |

# TG — Library and project management

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-001 | Favourite sample folders | Quick access to breaks and bass samples | Proposed |
| TG-002 | Recently used samples | Faster workflow | Proposed |
| TG-003 | Sample tags | Amen, Apache, kick, snare, bass, vocal | Proposed |
| TG-004 | Automatic project backups | Protect ongoing projects | Proposed |
| TG-005 | Project snapshots | Save track variations | Proposed |
| TG-006 | Project Collect All & Save | Package dependencies | Proposed |
| TG-007 | Missing sample recovery | Locate missing assets | Proposed |
| TG-008 | Sample library duplicate detection | Reduce SD clutter | Proposed |
| TG-009 | Project notes | Store production notes | Proposed |
| TG-010 | SD-card health diagnostics | Identify file and streaming errors | Proposed |

# TG — Break Lab

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-011 | Break Lab | Dedicated breakbeat editing page | Proposed |
| TG-012 | Intelligent transient slicing | Adjustable detection sensitivity | Proposed |
| TG-013 | Beat-grid slicing | 4, 8, 16, 32 or 64 divisions | Proposed |
| TG-014 | Drum classification | Identify kicks, snares, hats and ghost notes | Proposed |
| TG-015 | Slice colours | Colour-coded drum types | Proposed |
| TG-016 | Slice lock | Protect manually positioned markers | Proposed |
| TG-017 | Slice reverse | Reverse individual hits | Proposed |
| TG-018 | Individual slice pitch | Tune individual hits | Proposed |
| TG-019 | Individual slice gain | Balance hits | Proposed |
| TG-020 | Individual slice envelopes | Shape attack and decay | Proposed |
| TG-021 | Slice crossfades | Reduce clicks | Proposed |
| TG-022 | Breakbeat rearranger | Generate variations from slices | Proposed |
| TG-023 | Ghost-note generator | Quieter rhythmic subdivisions | Proposed |
| TG-024 | Drum roll generator | Programmable snare rolls | Proposed |
| TG-025 | Breakbeat layering | Layer hits from two breaks | Proposed |
| TG-026 | Groove extraction | Capture original timing | Proposed |
| TG-027 | Groove application | Apply extracted timing | Proposed |
| TG-028 | Break-to-pattern | Populate tracker from slices | Proposed |
| TG-029 | Pattern-to-break | Render rearranged drums | Proposed |
| TG-030 | Breakbeat templates | Jungle, rollers, Amen and garage | Proposed |

# TG — Vintage sampling

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-031 | Akai-inspired timestretch | Classic metallic character | Proposed |
| TG-032 | Vintage cycle stretch | Repeating waveform texture | Proposed |
| TG-033 | Stretch by BPM | Original and target tempo | Proposed |
| TG-034 | Stretch by bars | Fit musical length | Proposed |
| TG-035 | Stretch amount | Percentage control | Proposed |
| TG-036 | Grain-size control | Change stretch texture | Proposed |
| TG-037 | Amiga-style resampling | Vintage sampler character | Proposed |
| TG-038 | 8-bit processing | Controlled quantisation | Proposed |
| TG-039 | 12-bit sampler processing | Classic hardware sound | Proposed |
| TG-040 | Variable-rate resampling | Pitch and bandwidth character | Proposed |
| TG-041 | Vintage input saturation | Colour before quantisation | Proposed |
| TG-042 | Sample pitch correction | Correct tuning | Proposed |
| TG-043 | Automatic root-note detection | Pitched sample preparation | Proposed |
| TG-044 | Sample tempo detection | Suggest BPM | Proposed |
| TG-045 | Offline tape processor | Saturation, flutter, noise and filtering | Proposed |

# TG — Offline DSP plugins

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-046 | Drum Bus | Saturation, compression and transient shaping | Proposed |
| TG-047 | Break Enhancer | Bring out snares and ghost notes | Proposed |
| TG-048 | Parallel Compressor | Weight without losing transients | Proposed |
| TG-049 | Multiband Saturator | Protect low end while distorting bass | Proposed |
| TG-050 | Reese Builder | Detuned bass samples | Proposed |
| TG-051 | Sub Generator | Clean pitched subs | Proposed |
| TG-052 | 808 Generator | Pitch envelope and saturation | Proposed |
| TG-053 | FM Percussion Generator | Metallic kicks and percussion | Proposed |
| TG-054 | Rave Chord Generator | Sampled chord stabs | Proposed |
| TG-055 | Wavetable Generator | Original oscillator tables | Proposed |
| TG-056 | Wavetable Morph | Waveform transitions | Proposed |
| TG-057 | Spectral Freeze | Sustained textures | Proposed |
| TG-058 | Granular Cloud | Atmospheric samples | Proposed |
| TG-059 | Frequency Shifter | Inharmonic metallic effects | Proposed |
| TG-060 | Resonator Bank | Tuned percussion | Proposed |
| TG-061 | Stereo Mid/Side | Width and balance | Proposed |
| TG-062 | Tape Stop | Pitch-down effects | Proposed |
| TG-063 | Reverse Reverb | Transitions | Proposed |
| TG-064 | Loop Crossfade | Seamless sustained samples | Proposed |
| TG-065 | Batch Normalisation | Consistent sample preparation | Proposed |
| TG-066 | De-click | Remove discontinuities | Proposed |
| TG-067 | DC Offset Removal | Remove waveform bias | Proposed |
| TG-068 | Sample Tail Trimmer | Remove unnecessary silence | Proposed |

# TG — Sequencer

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-069 | Per-track pattern length | High | Proposed |
| TG-070 | Polymetric sequencing | High | Proposed |
| TG-071 | Rotate selected notes or tracks | High | Proposed |
| TG-072 | Shift selected notes in time | High | Proposed |
| TG-073 | Per-track groove | High | Proposed |
| TG-074 | Custom groove templates | High | Proposed |
| TG-075 | Humanise with percentage control | High | Proposed |
| TG-076 | Pattern variation generator | High | Proposed |
| TG-077 | Pattern mutation with parameter locks | High | Proposed |
| TG-078 | Conditional note triggering expansion | High | Proposed |
| TG-079 | Advanced ratchets and retriggers | High | Proposed |
| TG-080 | Accelerating and decelerating rolls | High | Proposed |
| TG-081 | Random slice selection | High | Proposed |
| TG-082 | Weighted slice probabilities | High | Proposed |
| TG-083 | Per-step synth preset selection | Investigate | Proposed |
| TG-084 | Per-track MIDI input filtering | High | Proposed |
| TG-085 | Pattern morphing | Medium | Proposed |
| TG-086 | Pattern snapshots | High | Proposed |
| TG-087 | Multiple clipboard slots | Medium | Proposed |
| TG-088 | Extended pattern undo history | High | Proposed |

# TG — Song Mode

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-089 | Song section names — Intro, Drop, Breakdown, Outro | Not ranked | Proposed |
| TG-090 | Loop selected Song Mode range | Not ranked | Proposed |
| TG-091 | Loop individual song sections | Not ranked | Proposed |
| TG-092 | Pattern repeat counts | Not ranked | Proposed |
| TG-093 | Section copy and duplicate | Not ranked | Proposed |
| TG-094 | Move complete song sections | Not ranked | Proposed |
| TG-095 | Colour-coded arrangements | Not ranked | Proposed |
| TG-096 | Arrangement markers | Not ranked | Proposed |
| TG-097 | Multiple arrangements within one project | Not ranked | Proposed |
| TG-098 | Queue next song section | Not ranked | Proposed |
| TG-099 | Performance scene snapshots | Not ranked | Proposed |
| TG-100 | Record live performance into arrangement | Not ranked | Proposed |
| TG-101 | Export individual arrangement sections | Not ranked | Proposed |
| TG-102 | Export stems by song section | Not ranked | Proposed |

# TG — Synth workflow

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-103 | Universal synth Mutate | Not ranked | Proposed |
| TG-104 | Synth preset favourites | Not ranked | Proposed |
| TG-105 | Preset categories | Not ranked | Proposed |
| TG-106 | Preset search | Not ranked | Proposed |
| TG-107 | Previous/next preset shortcuts | Not ranked | Proposed |
| TG-108 | Preset A/B comparison | Not ranked | Proposed |
| TG-109 | Preset morphing | Not ranked | Proposed |
| TG-110 | Synth macro performance snapshots | Not ranked | Proposed |
| TG-111 | Shared wavetable browser | High — CRAFTY first: separate folder and wavetable rows for Table 1 and Table 2, show filename independently of potentially long folder names, browse within selected folder, retain Off (Bank), show selection/load/error status. 24 Dec 2026: owner reports jog wheel appears ineffective in a large Virus TI2 folder; investigate display truncation, indexing limits and WAV load failure separately; cause unconfirmed. Preserve existing TableIndex IDs, saved patch/bank compatibility, audio continuity and sample capacity. Assess CPU/RAM cost and upstream CE-022 before implementation. | Proposed |
| TG-112 | Wavetable waveform preview | Not ranked | Proposed |
| TG-113 | Wavetable position visualisation | Not ranked | Proposed |
| TG-114 | Modulation matrix overview | Not ranked | Proposed |
| TG-115 | Graphical envelope editing | Not ranked | Proposed |
| TG-116 | Graphical filter response | Not ranked | Proposed |
| TG-117 | Filter spectrum analyser | Not ranked | Proposed |
| TG-118 | Oscillator waveform display | Not ranked | Proposed |
| TG-119 | Synth voice freeze and resample | Not ranked | Proposed |
| TG-120 | Automatic multisample generation | Not ranked | Proposed |

# TG — Mixer and mastering

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-121 | Master parametric EQ | Continuous DSP | Proposed |
| TG-122 | Per-track EQ | Potentially substantial CPU | Proposed |
| TG-123 | Master tape saturation | Continuous DSP | Proposed |
| TG-124 | Master soft clipper | Relatively lightweight | Proposed |
| TG-125 | Improved master compressor | Continuous DSP | Proposed |
| TG-126 | Sidechain ducking | Moderate | Proposed |
| TG-127 | Kick-triggered bass ducking | Potentially lightweight | Proposed |
| TG-128 | Mixer peak hold | Low | Proposed |
| TG-129 | RMS metering | Low–medium | Proposed |
| TG-130 | Spectrum analyser | Configurable GUI processing | Proposed |
| TG-131 | Stereo correlation meter | Low | Proposed |
| TG-132 | Mixer gain reset | Minimal | Proposed |
| TG-133 | Mixer snapshots | Minimal when inactive | Proposed |
| TG-134 | Track freeze | Can recover playback CPU | Proposed |
| TG-135 | Bounce tracks to sample | Offline processing | Proposed |

# TG — POLAR interface

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-136 | Consistent POLAR theme | Not ranked | Proposed |
| TG-137 | Clearer selected-step highlighting | Not ranked | Proposed |
| TG-138 | Colour-coded instrument types | Not ranked | Proposed |
| TG-139 | Improved waveform visualisation | Not ranked | Proposed |
| TG-140 | Consistent filter and EQ spectrum design | Not ranked | Proposed |
| TG-141 | Context-sensitive help | Not ranked | Proposed |
| TG-142 | Built-in tips and shortcuts | Not ranked | Proposed |
| TG-143 | Searchable help files | Not ranked | Proposed |
| TG-144 | Customisable status bar | Not ranked | Proposed |
| TG-145 | Optional CPU and memory display | Not ranked | Proposed |
| TG-146 | High-contrast accessibility mode | Not ranked | Proposed |
| TG-147 | User-configurable shortcut assignments | Not ranked | Proposed |

# TG — Audio timing and visual synchronisation

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-148 | Plugin Delay Compensation (PDC) | High — sample-accurate alignment of processing paths | Proposed |
| TG-149 | Visual Delay Compensation (VDC) | High — audible transport, tracker rows, meters and playheads | Proposed |
| TG-150 | Low-latency performance mode | High — responsive live pad, MIDI and keyboard monitoring | Proposed |
| TG-151 | Timing diagnostics and DSP-Lab validation | High — measurable audio and visual timing | Proposed |

**Added 17 December 2026 — owner-requested roadmap addition.** Proposed assessment in Phase 3B (audio engine and plugin host); no implementation approval or confirmed existing defect.

- TG-148: Audit current desktop and hardware routing and upstream CE-004 before implementation. Use sample-based latency reporting and compensation at relevant routing joins, including serial/parallel effects, sends, returns and master processing. Preserve swing, microtiming and sample start positions. Handle latency changes, bypass, transport seeks and loops without clicks or stale delay buffers. Bound CPU and RAM cost; use hardware-specific limits and reject unsupported configurations safely.

- TG-149: Derive visual playback position from timestamped output audio and device latency rather than raw processing position. Align pattern row highlights, Song Mode/arranger playheads, sample cursors, note-trigger indicators, mixer meters and analysis displays with their relevant audible signal. Account for display refresh and presentation delay. Keep UI work off the audio callback and avoid double compensation. Distinguish immediate editing/input feedback from delayed audible-playback indicators.

- TG-150: Assess Studio (full PDC and VDC), Performance (reduced monitoring compensation where routing permits) and Diagnostic modes. Display actual monitored path latency and warn when live monitoring is not aligned with existing tracks. Do not imply that unavoidable plugin or device latency can be eliminated. Preserve recording placement and existing timing semantics.

- TG-151: Use DSP-Lab to verify impulse alignment at routing joins to within one sample for correctly reported deterministic latencies, and measure live input-to-output latency. Test zero and mixed delays, changing buffers/sample rates, routing, bypass, loop/seek and plugin latency changes; check for dropouts, allocations and regressions. Compare timestamped visual events against physical audio/display capture; proposed desktop visual target within one display refresh interval under normal load, measured rather than guaranteed. At 170 BPM a sixteenth note is approximately 88.24 ms, so report errors in milliseconds and musical steps. Protect existing DSP sound, project compatibility, hardware recovery and sample capacity.

Shared engineering candidate for Paula's Revenge and Twisted Tracker desktop; hardware feasibility must be assessed separately. No firmware or repository changes authorised by this register entry.

# Synth audition workflow

| ID | Idea | Priority / detail | Status |
| --- | --- | --- | --- |
| TG-152 | NOTE octave and root-key shortcuts in Synth Editor | High musical usefulness; expected low CPU/RAM cost, UI interaction complexity to assess | Proposed |

Added 23 December 2026 from owner hardware testing of fc60c05. TWP-F01 already works in the Pattern Editor; extend it to the Synth Editor for pad auditioning without leaving parameter editing. Reuse the existing pad root-note remapping and octave/semitone controls, preserve current edit focus, avoid conflicting button assignments and stuck notes, and never transpose existing pattern notes. Check upstream overlap before implementation. This is a proposed enhancement, not a failure of the accepted Pattern Editor shortcut or approval to develop.

# Additional concepts without original IDs

- TG REESE X: multi-oscillator dark D&B bass (medium complexity).

- TG ACID: 303-inspired engine (medium).

- TG DRUM: percussion synthesis (medium).

- TG DUB: chords, stabs and dub textures (medium).

- TG VECTOR: four-source vector synthesis (high).

- TG RESONATOR: modal/physical modelling (high).

- TG FM: FM bass and percussion (medium).

- TG GRAIN: granular textures (high).

- TG PULSE: vintage digital/chiptune (medium).

- TG MUTATOR Lite: selected MUTATOR algorithms (high).

- Investigate selected MUTATOR X modules and DREADNAUGHT FM algorithms, plus LarkOS and Aisjam generators, subject to licensing and resource checks.

- SONIC-VAULT export of organised sample packs, tempo metadata and Tracker-ready libraries.

# Engineering guardrails

Compare upstream before merging; do not add claimed CPU savings together. Keep plugin identity, patch recall and automation stable; measure executable memory, sample pool and peak CPU. No loss of sample capacity, heap, sound quality or functionality; no clock or FlexRAM changes without owner approval. Prefer offline DSP and desktop-assisted analysis. No direct merge into main; use separate integration branches, recovery packages, consolidated CI and independent DSP-Lab validation where appropriate. The original review was visual and release-note based, not a full narration transcription or source audit.

# References

[Official CE announcement](https://backstage.polyend.com/t/polyend-tracker-ce-firmware-update-v1-1-0/25400)

[CE changelog](https://github.com/polyend/tracker-ce/blob/main/CHANGELOG.md)

[Twisted Tracker repository](https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker)

# How to use this register

Ask: ‘Open the Twisted Tracker Development Ideas Register and review TG-011 to TG-030’ or ‘Prepare a Claude implementation prompt for TG-077’. Keep proposed, approved, in progress, implemented and verified distinct. Append new ideas with new IDs; do not renumber old entries.
