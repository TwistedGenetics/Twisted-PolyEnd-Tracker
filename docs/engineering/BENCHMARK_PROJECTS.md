# Benchmark Projects (B01–B16, E01–E13)

**Status:** the recipes and the sample set are ready; the projects themselves have not been built yet.

The Tracker's project format is binary and is written by the unit itself, so the projects cannot be generated off the unit without changing an established format, which the mandatory restrictions forbid. Instead, they are made reproducible this way:

1. **The same samples everywhere.**
   - Run `python3 tools/perf/make_bench_samples.py <folder>`. It uses the Python standard library only, fixed formulas and a fixed seed, and writes 25 WAV files (≈ 85 MB) plus `MANIFEST.sha256`.
   - Compare it with `tools/perf/bench/REFERENCE_MANIFEST.sha256` (made with Python 3 on Linux; manifest SHA-256 `576bfc04…cba3ca`).
   - If any file differs on another machine (a different maths library can change the last bit of a sample), use the files from the machine that matches, or record the new manifest with the results.
2. **The same build steps.** Follow the recipes below on the unit, one project per benchmark, saved as `PB01` … `PB16` and `PE01` … `PE13`.
3. **Freeze them.** Copy the project folders from the card and record the SHA-256 of every file in the table at the end. They can also be committed to `tools/perf/projects/` if the owner agrees. From then on every run uses those exact files.

## Sample set

| Files | Content | Use |
|---|---|---|
| `R_MONO_01` … `08` | 0.5 s mono decaying tones (A1 to D3) | Resident (RAM) one-shots |
| `R_STEREO_01` … `08` | 2 s stereo detuned tones | Resident stereo |
| `R_BREAK_170` | 2-bar drum-like loop at 170 BPM, mono | Slices (B08) |
| `S_STEREO_01` … `08` | 60 s stereo sweeps over noise | Streaming: import with **Mem: [S]** in the sample importer |

Copy the folder to the card as `/PerfBench/Samples`.

## Common settings

These apply unless a recipe says otherwise:
- tempo 170 BPM
- pattern length 64 steps
- one pattern, looped
- master volume unchanged
- no external MIDI
- a fresh project: **New Project** first, so default FX settings are used

## Recipes

| Project | Steps |
|---|---|
| PB01 | New project, then save. No instruments. (B01 idle uses it stopped.) |
| PB02 | Instruments 1–4: `R_MONO_01`–`04` (Mem: RAM). Tracks 1–4: note C-4 on every 4th step. No FX. |
| PB03 | Instruments 1–8: `R_STEREO_01`–`08` (RAM). Tracks 1–8: C-4 on every step. Each track: one per-track FX of your usual kind; note which ones in the results table. |
| PB04 | PB03 plus reverb and delay sends at about half on every track, and master enhancer on. |
| PB05 | Synth part 1 = CRAFTY, preset 1. One track plays a 4-note chord (C-E-G-B) on every 4th step, 8 voices. |
| PB06 | Synth parts 1–3 = SUB, JUNO, CRAFTY (preset 1 each). A DX7 part replaces one of them if only 3 parts exist; record which. Chords as PB05 on three tracks. |
| PB07 | Instruments 1–8: `S_STEREO_01`–`08` imported with **Mem: [S]**. Tracks 1–8: C-4 on step 1 only (each plays for the whole loop). |
| PB08 | PB07, but each track retriggers on every 2nd step, with the start point changed every 8 steps. |
| PB09 | PB03, plus external MIDI clock in and 4 tracks sending MIDI notes out; an external sequencer sends 16th notes on 4 channels. |
| PB10 | PB05. During the run, change the CRAFTY preset every 5 s (20 changes). |
| PB11 | PB06. During the run, press Random Patch on each synth in turn every 5 s. |
| PB12 | PB03. During the run, visit every main screen, the instrument list and the file browser. |
| PB13 | PB09. Use Capture (Shift + Instr) 10 times during the run. |
| PB14 | PB03 copied to 8 patterns, with a song of Twisted sections and Loop Section jumps every 8 bars. |
| PB15 | PB01. While stopped: import a 60 s stereo file, apply 3 `.ptfx` effects in the sample editor, then save. |
| PB16 | PB06 and PB07 combined (synths on tracks 1–3, streaming on 4–8), played for 60 min. |
| PE01–PE13 | One synth part with the engine from BENCHMARK_SPECIFICATION §5, preset 1, and one track with a 4-note chord on every 4th step (8 voices). PE06 (drum) uses 16 hits per bar instead. |

## Frozen project hashes

| Project | Firmware used to make it | Folder SHA-256 list | Date |
|---|---|---|---|
| — | — | — | — |
