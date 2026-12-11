# Twisted Polyend Tracker — Phase 2 Feature Development

## Owner authorisation

The owner has approved development of the following features:

- TWP-F01 — Front-panel keyboard octave and root-key shortcuts.
- TWP-F02 — CRAFTY expansion with 512 new presets.
- TWP-F03 — Intelligent CRAFTY patch randomisation.
- TWP-F04 — SUB synthesiser redesign and improvements.
- TWP-F05 — SUB expansion with 128 new presets.

ChatGPT remains the independent engineering reviewer. Claude is responsible for implementation. The owner retains final approval.

Use parallel development where practical. Preserve the existing production firmware candidate fd914ed and all accepted stability and performance improvements. Do not assume final production hardware approval has been granted.

---

# Workstream 1 — Front-panel keyboard shortcuts

## TWP-F01

Allow the owner to change the playable pad keyboard's octave and root key directly from the normal Pattern Editor without opening the configuration menu.

### Proposed controls

| Button combination | Function |
|---|---|
| Hold NOTE + Up | Octave +1 |
| Hold NOTE + Down | Octave -1 |
| Hold NOTE + Right | Root key +1 semitone |
| Hold NOTE + Left | Root key -1 semitone |

### Requirements

- Audit existing button combinations before assigning shortcuts.
- Preserve normal NOTE button behaviour.
- Preserve pattern navigation, selection, recording and editing.
- Do not accidentally transpose existing pattern notes.
- Change the actual playable pad keyboard mapping, not just the virtual keyboard.
- Reuse existing keyboard configuration functions wherever possible.
- Display a temporary confirmation showing the current root key, scale and octave.
- Refresh pad lighting immediately.
- Prevent stuck notes when changing keyboard settings.
- Support repeated adjustments while holding NOTE.
- Preserve existing configuration persistence behaviour.
- Work during playback and recording where safe.

Investigate whether equivalent functionality already exists before implementing new code.

Prioritise Tracker+. Preserve compatibility with Tracker Mini and Original Tracker.

---

# Workstream 2 — CRAFTY preset expansion

## TWP-F02

Expand CRAFTY with 512 additional professionally designed presets, retaining all 64 existing factory presets and 128 user preset slots.

### Preset allocation

| Category | Quantity |
|---|---:|
| Reese and dark D&B basses | 80 |
| Jungle and atmospheric basses | 48 |
| Sub and deep basses | 48 |
| Neuro and distorted basses | 48 |
| UK Garage and Speed Garage | 64 |
| Pads and atmospheres | 64 |
| Chords and stabs | 48 |
| Leads | 32 |
| Plucks and arpeggios | 32 |
| Experimental and FX | 48 |
| **Total** | **512** |

### Sound design direction

Prioritise sounds suitable for:

- Early and modern Jungle.
- Bristol Drum & Bass.
- Dark rollers.
- Techstep.
- Atmospheric Drum & Bass.
- UK Garage.
- Speed Garage.
- Deep House.
- Tech House.
- Bass House.

Use original sound designs inspired by these genres rather than copying proprietary commercial preset libraries.

### Technical requirements

CRAFTY currently uses a native 128-byte patch structure.

Investigate the existing factory and user preset architecture, parameter storage, preset indexing, SD-card storage and project serialisation.

Implement an expandable preset-bank architecture.

Requirements:

- Prefer SD-based expansion banks or another memory-efficient approach.
- Avoid loading the entire library into fast RAM.
- Do not consume existing sample memory.
- Preserve all existing preset IDs.
- Ensure old projects recall their original sounds.
- Ensure newly saved projects retain their sounds even if preset banks are renamed, moved or unavailable.
- Provide stable preset identifiers.
- Support user-created banks.
- Support importing and exporting individual presets and complete banks.
- Allow future expansion beyond 512 additional presets.
- Do not impose unnecessary fixed limits.
- No SD-card access from the real-time audio interrupt.

### Preset quality control

Do not generate hundreds of uncontrolled random patches and classify them as a finished sound library.

Create a deterministic offline preset-generation and validation tool.

Validate:

- Parameter ranges.
- Audible output.
- Excessive clipping.
- DC offset.
- Unintended sustained notes.
- Resonance stability.
- Low-frequency response.
- Envelope behaviour.
- Excessive CPU consumption.
- Duplicate and near-duplicate sounds.
- Reverb and delay tail behaviour.
- Musical tuning.

Generate audition examples where practical for independent review.

Use DSP-Lab validation where appropriate, without creating unnecessary dependencies in the Tracker firmware.

---

# Workstream 3 — CRAFTY intelligent patch randomisation

## TWP-F03 — CRAFTY Mutate

Implement an intelligent patch mutation system that uses the currently edited sound as its starting point.

The randomiser must operate on the actual effective patch, including existing parameter edits, rather than simply selecting another factory preset.

### Randomisation amount

Provide an adjustable control from 0% to 100%, in 1% increments.

| Amount | Intended behaviour |
|---|---|
| 0% | Original patch, completely unchanged |
| 1–15% | Subtle variations |
| 16–35% | Related musical sounds |
| 36–60% | Creative variations |
| 61–85% | Experimental sounds |
| 86–100% | Maximum permitted variation |

Default to 25%.

The percentage should control the permitted magnitude of parameter changes, using parameter-specific musical ranges and weighting.

Do not apply naive uniform randomisation to every parameter.

### Parameter groups

Allow the owner to enable or lock:

- Oscillators and wavetables.
- Filters.
- Amplifier envelopes.
- Filter envelopes.
- LFOs and modulation.
- Modulation matrix.
- Distortion and character.
- Chorus, delay and reverb.
- Pitch and tuning.
- Arpeggiator.

Pitch, tuning, arpeggiator and effects should initially be protected by default.

### Randomisation behaviour

- Continuous parameters should use bounded, weighted changes.
- Stepped and enumerated parameters should use appropriate selection probabilities.
- Respect dependencies between parameters.
- Avoid unsafe gain combinations.
- Avoid invalid modulation destinations.
- Preserve tuning unless explicitly unlocked.
- Avoid unintended infinite release or feedback.
- Avoid unnecessary changes to inactive parameters.
- Use perceptually appropriate scaling where possible.

### Proposed interface

Add a CRAFTY Mutate page containing:

- Randomisation percentage.
- Parameter group selection and locks.
- Mutate.
- Keep.
- Revert.
- Undo.
- Save As.

The main encoder should adjust the percentage when the percentage control is selected.

Map the remaining functions to appropriate Tracker screen buttons.

Allow repeated mutations from the original captured patch, with an optional cumulative mutation mode.

Maintain an original patch snapshot so the owner can always return to the starting sound.

Changes must remain temporary until accepted. Cancellation must restore the original patch exactly.

Ensure randomisation does not create partially updated parameters in active audio voices.

Perform random number generation and patch mutation outside the audio interrupt.

### Future reuse

Design the mutation engine as a reusable component with synth-specific parameter definitions.

It should eventually support:

- CRAFTY.
- REESE.
- JUNO.
- SUB.

Do not implement those additional integrations unnecessarily during this phase.

---

# Workstream 4 — SUB synthesiser redesign

## TWP-F04

The owner is dissatisfied with the current SUB synthesiser's sound.

The existing SH-101-inspired architecture and 13 factory presets are not sufficient for the owner's requirements.

Perform an engineering and musical assessment of the current implementation before redesigning it.

Investigate:

- Oscillator quality.
- Low-frequency response.
- Oscillator phase behaviour.
- Pitch accuracy.
- Gain staging.
- Filter behaviour.
- Envelope response.
- Distortion quality.
- Aliasing.
- Clean-sub crossover behaviour.
- Glide and legato.
- CPU efficiency.

Identify any implementation problems rather than assuming that additional presets alone will solve them.

### Proposed SUB architecture

Develop an improved bass synthesiser specifically suited to Jungle, Drum & Bass, Garage and bass-oriented electronic music.

Include or improve:

1. Dedicated sine oscillator.
2. Triangle oscillator.
3. Saw and pulse oscillators.
4. Clean sub oscillator.
5. Adjustable harmonic content.
6. Adjustable oscillator phase reset.
7. Pitch envelope with amount and decay.
8. Punch and transient shaping.
9. Improved saturation and distortion.
10. Protected clean low-frequency layer.
11. Distorted upper-frequency layer.
12. Adjustable crossover or frequency split.
13. Mono legato.
14. Adjustable portamento.
15. Improved amplifier and filter envelopes.
16. Low-frequency phase consistency.
17. Controlled output gain.

Evaluate whether selected features can be implemented efficiently using existing DSP components.

Do not introduce unnecessary oversampling or expensive processing without engineering justification and performance measurements.

### Sound modes

Provide useful starting modes for:

- Pure sub.
- Harmonic sub.
- 808 bass.
- Punchy Jungle bass.
- Dark D&B bass.
- Garage bass.
- Acid bass.
- Distorted bass.
- Deep House bass.

### Compatibility

Preserve the existing SUB engine behaviour for old projects.

Use a legacy mode, versioned patch structure or separately selectable engine if necessary.

Do not silently change existing SUB patches.

Submit the proposed DSP architecture, parameter mapping and estimated processing cost for independent engineering review before committing to an incompatible redesign.

---

# Workstream 5 — SUB preset expansion

## TWP-F05

Create 128 new presets for the improved SUB engine.

| Category | Quantity |
|---|---:|
| Clean sine and triangle subs | 24 |
| Harmonic subs | 16 |
| 808 basses | 16 |
| Jungle basses | 24 |
| Dark D&B basses | 16 |
| UK Garage and Speed Garage | 16 |
| Acid and Tech House basses | 8 |
| Experimental basses | 8 |
| **Total** | **128** |

Preserve the existing 13 factory presets.

Apply the same musical quality and technical validation requirements as the CRAFTY library.

---

# Engineering restrictions

All previous Performance Recovery restrictions remain active.

Do not:

- Reduce sample capacity.
- Reduce heap allocation.
- Increase the processor clock.
- Reduce audio quality.
- Change the sample rate or interpolation quality.
- Introduce global fast-math settings.
- Reallocate FlexRAM banks without owner approval.
- Break existing projects.
- Change existing preset IDs.
- Reintroduce previously corrected stability problems.
- Perform SD-card operations from audio interrupts.
- Add unnecessary continuous processing overhead.
- Overwrite the approved recovery firmware.
- Merge to main without owner approval.

CRAFTY Eco mode remains deferred.

The existing production candidate must remain independently available.

# Development strategy

Use separate feature branches for:

- feature/keyboard-shortcuts
- feature/crafty-preset-library
- feature/crafty-mutate
- feature/sub-engine-v2

The CRAFTY preset and mutation workstreams should coordinate around a common patch representation and preset storage architecture.

Develop keyboard shortcuts immediately, following the button-conflict audit.

Develop the CRAFTY workstreams in parallel with the SUB engineering investigation.

Minimise GitHub Actions usage. Run local tests where approved infrastructure permits. Batch CI builds and avoid duplicated workflows.

Use the existing engineering documentation and CLAUDE.md. Avoid unnecessary new documents.

# Acceptance criteria

- All existing mandatory regression tests pass.
- Existing projects retain their original sounds.
- Existing preset indices remain valid.
- CRAFTY expansion supports at least 512 new presets.
- SUB expansion supports at least 128 new presets.
- CRAFTY mutation at 0% produces an identical patch.
- Locked parameters remain unchanged.
- Revert restores the original patch exactly.
- Keyboard shortcuts do not modify recorded notes.
- No stuck notes or conflicting button actions.
- No additional idle CPU cost of significance.
- No unacceptable regression in worst-case processing performance.
- No sample-memory capacity reduction.
- No new allocation failures, audio overruns or streaming underruns.

Submit consolidated engineering results for independent review.

Do not produce numerous incremental owner test builds. Consolidate compatible features into meaningful test packages.

Proceed with Phase 2 feature development.
---

# Authorisation to proceed (Jamie, 11 Dec 2026)

The owner authorises Phase 2 development to proceed in parallel with final production firmware validation.

Branch authorisation: update CLAUDE.md to permit feature/ branches alongside the existing perf/, fix/ and pkg/ branches. Authorised branches: feature/keyboard-shortcuts, feature/crafty-preset-library, feature/crafty-mutate, feature/sub-engine-v2. Base these branches on the reviewed production candidate fd914ed.

Production firmware protection: ChatGPT has already cleared fd914ed for controlled hardware testing. Final owner hardware acceptance remains outstanding.
- Preserve the production firmware and its recovery package.
- Do not modify the production candidate.
- Do not merge new features into the production candidate or main.
- If hardware testing identifies a production defect, correct it independently and propagate the accepted correction to the feature branches.

Development authorisation — proceed immediately with:
1. Keyboard shortcut conflict audit and implementation.
2. CRAFTY expandable preset architecture and 512 new presets.
3. CRAFTY Mutate with percentage-based randomisation and parameter locking.
4. SUB engine engineering assessment and redesign proposal.
5. SUB library of 128 new presets following architecture approval.

Use parallel development wherever practical. Coordinate the CRAFTY preset and mutation workstreams around a shared patch representation.

Engineering controls: all previous performance, memory, audio quality and compatibility restrictions remain active. Minimise GitHub Actions consumption through consolidated CI runs and local validation where available. Do not request unnecessary intermediate owner tests. Submit significant engineering decisions and consolidated results to ChatGPT for independent review.

This authorisation supersedes the previous restriction preventing feature development before production hardware acceptance. It does not authorise a production release or merge to main.

---

# Phase 2 — Independent engineering review (ChatGPT, 11 Dec 2026)

Provisionally accept TWP-F01 keyboard shortcuts. Include them in the first consolidated feature test build.

CRAFTY library and Mutate: approve the proposed SD bank architecture and materialised patch storage, subject to exact project recall validation. Proceed with: SD bank browser and loader; Save As, import and export; Mutate interface; percentage control and parameter locks; Undo, Keep and Revert; preserve existing factory and user presets.
- Do not silently discard arpeggiator patterns when saving. Warn the user and require explicit acceptance of any unsupported conversion.
- Add bank integrity checks, malformed-file validation and safe interrupted-write recovery.
- Prefer staged atomic patch application at audio block boundaries if the proposed interrupt-disabled batch causes excessive latency. Emulation alone cannot establish acceptable hardware interrupt duration.
- Investigate the CRAFTY DC issue. Restrict DC-prone mutations and verify safe results across the full mutation range. An optional DC blocker may be proposed, default off, but do not change existing patch behaviour without owner approval.
- Accept the default mutation locks.

SUB2 architecture: approve a separate SUB2 engine prototype, appended without changing existing instrument IDs. Preserve classic SUB bit-exactly. Approve: dedicated clean sine and triangle sub layer; independent upper harmonic layer; protected low-frequency path; pitch envelope; phase reset; punch and retrigger controls; improved glide and legato; drive before VCA as the new default, with selectable post-VCA behaviour; removal of continuous noise injection, subject to self-oscillation validation; ADAA1 investigation for hard clipping and folding.
- Validate ADAA behaviour during changing drive parameters and near-zero input differences.
- Ensure phase reset does not produce unintended clicks, and measure post-distortion low-frequency leakage from the upper layer.
- Measure oscillator accuracy, aliasing, DC, gain staging, repeated-note consistency, crossover behaviour, envelope performance and worst-case CPU consumption.
- Proceed with the 128 SUB2 presets after successful prototype validation.

Integration: continue parallel development. Preserve the production candidate and recovery firmware. Run local validation and consolidate CI usage. Submit one meaningful integrated feature candidate for independent review. Do not request multiple minor owner tests. All existing performance and memory restrictions remain active. Proceed.
