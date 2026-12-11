# Phase 2 — consolidated results for independent review (11 Dec 2026)

TASK.md: Phase 2 (TWP-F01 to F05), authorised by Jamie in parallel with fd914ed's production validation.
fd914ed, its package (`pkg/production-fd914ed`) and the recovery firmware are untouched. Nothing is merged to main or
into the production candidate. The four feature branches start from `936c260` (fd914ed's firmware source, with
docs-only commits on top). **No owner test is requested yet; no CI run was used.**

| Item | Branch / commit | State | For review |
|---|---|---|---|
| TWP-F01 keyboard shortcuts | `feature/keyboard-shortcuts` `f438d42` | Implemented, local build | the mapping (below) |
| TWP-F02 CRAFTY library | `feature/crafty-preset-library` `2a78db9` | Shared model in firmware (object-identical); 512 presets done; loader not yet built | `phase2-crafty-library-mutate-2026-12-11.md` on `feature/crafty-mutate` |
| TWP-F03 CRAFTY Mutate | `feature/crafty-mutate` `7263afc` | Engine and tests done; page not yet built | same document |
| TWP-F04 SUB assessment | `feature/sub-engine-v2` `8b148c4` | Measured; v2 proposed; no SUB code changed | `phase2-sub-v2-proposal-2026-12-11.md` on that branch |
| TWP-F05 SUB presets | — | Waits for the SUB2 architecture's approval | — |

## TWP-F01 — keyboard shortcuts
**Button audit.** The proposed "hold NOTE + arrows" is already a control on the Tracker+ and original Tracker.
Holding NOTE opens the note popup after 500 ms, and there the arrows pick a note (±1 semitone, ±1 octave); with REC
on, releasing NOTE writes that note into the step. In the first 500 ms, NOTE + arrows moves the cursor. NOTE + a
screen button also has a meaning in that first 500 ms (NOTE + Invert inverts notes only). Once the popup is open,
the screen buttons do nothing on the Tracker+. Jamie chose (11 Dec): **hold NOTE until the popup opens, then screen
buttons 0 / 1 / 6 / 7 = Oct − / Key − / Key + / Oct +**. That is the Mini's Oct−/Oct+ layout, on the Mini's bottom
bar control, with the current key, octave and scale in its middle.

- It changes `padBoardRootNote` through Config > Pads' own `setPadBoardValues()`: the same value, the same pad
  remap, and saved with the project as before. Octave ±12 and key ±1 semitone, within Config's 37 root notes
  (C1–C4); an octave step that would leave that range does nothing, so it never changes the key.
- No note is written or transposed: a shift marks the hold, and releasing NOTE then inserts nothing. Choosing a note
  afterwards (pad, encoder or arrows) is a note choice again and is written as usual.
- No stuck notes: `sequencer.stopManualNotes()` before each remap, as opening the note popup already does. Pad
  lighting and the popup's note grid are redrawn at once. It works during playback and recording. The Mini is
  unchanged (compiled out).
- Local build (firmware compiler) against fd914ed: **ITC +0 B (127,816 B)**, DTC +48 B (the bar's labels), OC and
  external RAM unchanged, flash +1.4 KB. `itc_hot_scan` and `itc_cold_scan`: identical. No audio code touched.
- Hardware: not yet tested. It goes into the first consolidated test package.

## Findings across Phase 2
1. CRAFTY carries DC (oscillator modifiers; 11 of 64 factory presets above 0.01, up to 0.178), with no DC blocker in
   the engine. Question for review and Jamie: an optional blocker (off by default), or keep Mutate away from those
   modifiers.
2. SUB: no sine oscillator, a leaky clean-sub split, DC in its 25 % sub mode (−16.6 dBFS), repeated notes 3.3 dB
   hotter than fresh ones. Proposal: a separate SUB2 engine; the classic SUB stays bit-exact for old projects.

## Next
After review: the CRAFTY bank loader, Save As, import/export and the Mutate page; the SUB2 prototype (measured), then
the 128 SUB2 presets. Then one consolidated candidate (F01 + CRAFTY, then SUB2): local build and ITC report,
`mandatory_tests.sh`, `compare_arm.sh`, `run_dsp_checks.sh`, one CI run, and one owner test package covering
everything together.
