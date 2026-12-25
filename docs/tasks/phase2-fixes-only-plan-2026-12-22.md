# Phase 2 fixes-only plan (22 Dec 2026)

For ChatGPT's review. Planning only: no source change, build or CI run has been made. Baseline: source `f92b542`,
package `pkg/phase2-f92b542` (`6581342`), CI 48974481782. Both are left as they are.

## Hardware result of `f92b542` (owner, Tracker+, production and diagnostic builds)

| Status | Items |
|---|---|
| Accepted | Busy and light project playback, swing, synth part volume, NOTE octave/root shortcuts, CRAFTY Library, existing SUB |
| Failed | CRAFTY Mutate percentage (TWP-070); SUB2 factory presets (TWP-071) |
| Not tested | MIDI clock in and out (no equipment); SUB2 CPU; SUB2 preset save and reload; production-build items Jamie has not named |

The figures below come from the brief. The raw f92b542 logs are not in the repo or in Jamie's Downloads (only the 9 Dec files are).

## 1. Root causes

**TWP-070, Mutate percentage: confirmed defect.** `cLabel::setText2()` keeps the pointer it is given, and
`refreshControl()` only queues the label; it is drawn later. `mutShow()` and `mutEncoder()` (`CraftyLibraryUi.cpp`)
both pass a local `char amount[8]`, which no longer exists when the label is drawn. ChatGPT's diagnosis is right.

**TWP-072, popups: same fault, found in the review; not reported by Jamie.** `mtPopups.show()` also keeps the pointer.
Three places pass local text: bank import ("Imported … banks"), Library preview (the fit warning) and Save As
("Saved to My Presets: …"). Every other label and popup in the file uses fixed or persistent text.

**TWP-071, SUB2 presets: probable cause; Jamie's observation is needed to confirm it.** The section grid ignores the
engine's own `shortName`. It names a tile only if the section name contains a known word ("Filter", "LFO",
"Oscillator" …). SUB2's **first tile, "Sub", which holds Preset, matches nothing and is blank**; so are Upper, Pitch,
Punch, Drive and Amp. The tile can still be selected.

| Checked | Result |
|---|---|
| Preset metadata (host run of the real engine) | 128 names, all different, none empty, longest 13 characters; range 0–127 |
| Registration, engine ID, value list, list limit | Correct by reading. The list allows 1,024 entries; CRAFTY's 192 use the same code |
| Blank tiles in other engines (by the same rule) | "Pulse Width" in SUB and JUNO; "Preset" in CRAFTY. Engines in the prebuilt library not checked; test 4 covers them |

Not excluded: Jamie may have looked in the synth **Load** screen, which lists only saved patch files, for every engine.
CRAFTY's Preset tile is blank too, so a blank tile alone does not prove the case.

## 2–3. Proposed changes and files

| Fix | File | Change |
|---|---|---|
| TWP-070 | `core/interface/instrumentEditor/CraftyLibraryUi.cpp` | `char amountText[8]` in `MutState`; one helper formats it and refreshes the label; both functions use it |
| TWP-072 | same file | Persistent text (two 48-character lines) for the three popups |
| TWP-071 | `core/interface/instrumentEditor/SynthPatchEditor.cpp` (mixed line endings: preserve) | When no known word matches, show `section.shortName`. Icon unchanged (none). Tile text holds 7 characters; all the new labels fit. Tiles that match today do not change |

About 25 lines. No change to the display classes, SUB2, engine IDs, parameters, project format or any audio code.
Rejected: copying text inside `cLabel` or the popups (global change), and renaming SUB2's sections (fixes one engine only).

## 4. Memory and CPU

Estimates until built: external RAM about +104 bytes (about 28.8 KB free); flash under 1 KB; ITC, DTC, heap and sample
memory +0. No new allocation and no work in the audio interrupt, so no CPU change is expected or claimed.

## 5. Automated regression tests

1. Percentage: 0, 1, 2, 10, 25, 50, 75, 99, 100, then all of 0–100. Text is read after the caller has returned and the stack has been overwritten, and must equal the engine's amount.
2. Text lifetime: a scan that fails if a local buffer reaches a label or popup in the CRAFTY UI. Run on `f92b542` it flags all six calls: three percentage, three popup.
3. SUB2: 128 unique names, range, and save/reload of all 128 selections with matching parameter values.
4. Section tiles: every section of every engine has a label; labels that exist today are identical.
5. Existing gates on the final tree: `mandatory_tests.sh`, `compare_arm.sh` (0 differing), `run_dsp_checks.sh`, `bank_check.py`, `startup_audit.sh --strict`, ITC scans. Audio and engine sources must be identical to `f92b542`.

## 6. Acceptance criteria

- **Mutate:** the full percentage shows from 0 to 100 %, matches the engine's amount, and stays right while turning, in playback, and after Locks or leaving and returning. Undo, Revert, Locks and Save As behave as before.
- **Popups:** import, fit-warning and Save As messages are complete and readable.
- **SUB2:** the first tile reads "Sub"; Preset lists all 128 names; the chosen preset sounds and survives project save and reload. SUB unchanged.
- **Firmware:** all tests in section 5 pass; ITC +0; `f92b542` package and recovery files untouched.

## 7. Diagnostic log, open findings and outstanding checks

The callers were identified by disassembling the packaged diagnostic image itself; no rebuild was needed.

| Measurement | Finding | Class |
|---|---|---|
| 1,546.5 µs hold in playback, `00004bf7` | `playerEngine::noteOn` (sample note with step FX), called by the sequencer. The code matches this function. Within one 2,902.5 µs block; 0 overruns. What takes the time is not known | Observation |
| 3,098.1 µs hold before playback, `601cf2e7` | `PatchImpl::deserialize` in the prebuilt synth library: 140 of 140 comparable bytes match. It applies a synth patch with audio held | Limitation, remaining risk (accepted Build G reached 3.52 ms) |
| 3,591.5 µs longest callback interval | 1.24 blocks. "Late" is counted from 1.5 blocks, so 0 late does not mean no delay | Consistent with the hold above |
| 580,479.4 µs file manager pass | One main-loop pass, not an interrupt hold. Accepted Build D had passes up to 1,278 ms. The exact operation is not logged | Expected for file work |
| 4 restart records | No processor fault; several versions. Not attributed to `f92b542` | No defect shown |

On the 3.10 ms hold: `WorkspaceProjectLoad.cpp` restarts audio and then loads the synth patches, so opening a project
can cause it with nothing playing. The log does not say which load it was. **Loading a synth patch during playback uses
the same path and can delay a block.** The hold is inside the closed library, so no fix is proposed here.

| Finding | Position | Class |
|---|---|---|
| TWP-067 heap damage | Fix is in D, E, G, H, `fd914ed`, `f92b542`; no new fault reported. Released v1.20.1, also the recovery firmware, still has it | Confirmed defect, fixed in candidates; closure is ChatGPT's |
| TWP-068 long holds | Now 3.10 ms (patch load) and 1.55 ms (playback), from 244.9 ms, which was a deliberate stop | Limitation, open |
| IR-013 did not start | Every package installed since Build A has started, `f92b542` included | Correction supported by hardware; closure is ChatGPT's |
| Mutate DC | A part playing wavetable files is measured with its patch's own banks; the files are not read | Limitation |
| MIDI clock in and out | OD-010 changed the sequencer clock; needs MIDI equipment | Unverified |
| SUB2 CPU | No SUB2 activity in the log | Unverified |

**Hardware checks after the fix (one session; accepted items are not repeated):**
1. Production build: starts; Mutate percentage; the Save As popup; SUB2 tile, preset list, save and reload; saved CRAFTY preset recalled with the banks renamed away; clean power cycle.
2. Diagnostic build: a project with SUB2 parts playing, and one synth patch loaded during playback. Return the raw `/TwistedPerf.txt` and `/TwistedCrash.txt`.
3. MIDI clock in and out: when equipment is available. Stays "not tested" until then.

## 8. Effort

Small: one Claude session, expected under an hour and mostly tests and local builds. Then one CI run, and about 15 minutes for Jamie.

## 9. Owner package

One package, replacing none of the existing ones: branch `fix/phase2-ui` from `f92b542`; after review, `pkg/phase2-fixes-<commit>` with only
packaging commits on top. Contents as before: production, diagnostic, recovery v1.20.1, manifest, short instructions.
Add the diagnostic `.axf` (or its symbol list) so addresses can be looked up directly.

## 10. Decisions for Jamie

1. Approve TWP-070 and TWP-071 as described.
2. Include TWP-072 (popups)? Recommended: same fault, same file.
3. The label fix also names blank tiles in CRAFTY ("Preset"), SUB and JUNO ("PWM"). Accept? Recommended; display only.
4. Approve one CI run and one package after ChatGPT's review of the code.
5. MIDI clock: accept release with it marked untested, or hold release until it can be tested?

**Needed from Jamie before TWP-071 is coded:** which screen he was on, or a photo of SUB2's Edit screen on the current firmware.
