# Checkpoint: v1.26.0 corrected and final, v1.27.0 multisamples (2 January 2027, second)
Answers docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-02b_v1.26.0_save_correction_and_v1.27.0.md, section 10. All of it is **tested on the computer only**. Nothing was built on GitHub, published or merged.

## 1. Commits
| What | Branch | Commit | Tests |
|---|---|---|---|
| **v1.26.0, final candidate** | `release/1.26.0` | **`cc2da8d76604b3b2a976d65a48576d83379c60e9`** (source `a8df9245`) | mandatory suite **71 of 71**; packaging from a fresh clone **14 of 14** |
| **Plugin test firmware** | `diag/plugins` | **`dae70955`**, unchanged | 64 of 64; seven plugins, 0 failed |
| v1.27.0, in development | `feature/v1.27.0` | `ceda69cc` | its own tests, build, stack, start-up, screen texts. **Full suite not run yet** |

## 2. The save correction
- A failed copy of a frozen or snapshot file now **fails the save**. So do failed copies of the song data, Break Lab data, mixer snapshots, sounds record and synth patches: they had the same fault.
- **The old recovery files stay whole.** New ones are written beside them and exchanged only when all are there. After a power cut it is the old set or the new one, never a mixture.
- The player sees **Project NOT saved**; the project stays open and "not saved", and no automatic backup is made from it. If opening can't read all of them, it says so.
- A file that is already damaged doesn't block saving and replaces nothing.
- Tests: 99 power cuts, a full card, each of the 8 copies failing once, ordinary save, Save As, duplicate, archive restore.

Nothing else changed in v1.26.0. Details: docs/tasks/release-1.26.0.md.

## 3. Plugin test firmware
Ready for its own build; nothing changed. 8 steps: docs/tasks/plugin-diagnostic-checklist.md. It is not a guarantee of audio deadlines. **OXIDE and sample storage for plugins: not begun.**

## 4. v1.27.0
| | State |
|---|---|
| **Multisamples (TG-120)** | **New:** a drawn keyboard with zones and loudness; **Record a Synthesiser**; save, load and duplicate a whole multisample as a folder that can be copied to another card (slices 49 to 64 included) |
| Recording in short | For the Virus, Iridium, Peak, S1100: lowest and highest note, interval, loudness steps, hold, tail. It shows time and memory first, sends the notes over MIDI, records Line In or USB, trims, finds the end of the release, loops with a crossfade, names and maps. **Left:** the Tracker's own synths, and a trial with real synths |
| **A Synth workflow** | **Modulation matrix (TG-114):** Edit Patch, Shift + button 6; every synth but PERC. Left: drawing envelopes, oscillator view for the other synths, one preset search for all |
| **B Break Lab** | **Drum replacement:** a hit of another instrument instead of the break's own, by kind. Already there: groove extraction and application, layers, slices one by one, break templates, rearranging. Left: shaping a groove, vintage processing of single slices beyond pitch, filter and bits |
| C Mixing | Not begun; needs ITC first |
| D Portability | Multisample folders. Rest not begun |
| E CE 1.1.1 | **The record, item by item: docs/tasks/ce-1.1.1-record.md.** 32 integrated, 10 partly, 6 in development, 7 superseded, 1 deferred. No new item this time |

Guides on the branch: docs/guide/Multisamples.md, Modulation_matrix.md, Milestone_10.md.

## 5. Figures
| | ITC of 131,064 | DTC of 360,448 | OC of 32,768 | External RAM free |
|---|---|---|---|---|
| v1.26.0 | 130,408 (656 free) | 354,944 | 30,376 | 40.6 KB |
| v1.27.0 so far | 130,640 (**424 free**) | 355,064 | 30,376 | 34.7 KB |
| Plugin test | 129,792 | 359,720 (**728 free**) | 28,840 | 20 KB |

The new v1.27.0 work took **no ITC**. Stack: deepest 7,272 B, unchanged. Sample memory unchanged. **Processor: nothing measured on a Tracker since v1.23.1.**

**Warning:** a live master EQ needs about 400 B of ITC, nearly all that is left. First way out: build seldom used audio functions smaller or in flash, with the sound checked to the bit. FlexRAM would be Jamie's decision; not proposed now.

**Register, 238 items:** released 102, hardware-verified 17, computer-tested 56, partly 15, in development 6, proposed 34, deferred 1, rejected 7.

## 6. Next
1. v1.27.0's full suite. 2. Recording the Tracker's own synths. 3. Drawing envelopes, preset search for every synth. 4. Groove shaping. 5. ITC, then mixing. 6. Portability, OXIDE's sample store.

## 7. Decisions for Jamie
1. **One GitHub build of v1.26.0**, `cc2da8d7`.
2. **One separate GitHub build of the plugin test firmware**, `dae70955`.

Hardware: one session, 18 checks, docs/tasks/release-1.26.0-checklist.md. v1.25.0 needs no installation of its own.
