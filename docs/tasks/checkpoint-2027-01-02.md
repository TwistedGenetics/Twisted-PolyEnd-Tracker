# Checkpoint: v1.26.0 finished, plugin test ready, v1.27.0 begun (2 January 2027)
Answers docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-02_v1.26.0_completion_and_v1.27.0.md, section 10. All of it is **tested on the computer only**. Nothing was built on GitHub, published or merged.

## 1. Branches and commits
| What | Branch | Commit | Mandatory suite |
|---|---|---|---|
| **v1.26.0, release candidate** | `release/1.26.0` | `80e220c7` (source `a573ab7c`) | **70 of 70**; packaging from a fresh clone **14 of 14** |
| **Plugin test firmware** | `diag/plugins` | `dae70955` | **64 of 64**; all seven plugins: 0 failed |
| **v1.27.0, in development** | `feature/v1.27.0` | `c4bd743a` | not run yet: only its own tests, the build, start-up, stack and screen-text checks |
| v1.25.0, built, not tried | `release/1.25.0` | `b687f922` | unchanged; contained in v1.26.0 |

## 2. v1.26.0
The three Freeze corrections, tests, figures and limits: **docs/tasks/release-1.26.0.md**. Nothing else was added. Guide, manual section 32, release notes and changelog are written.

## 3. Plugin test firmware
- New: the words `hang` and `crash` in `System/PluginTest.txt` make one plugin do that, 20 s after playing began, in its copy in memory only. This is step 8 of the sequence, without needing a faulty plugin. On the emulated processor, with all seven: silent within 2 ms, registers whole, another plugin plays on, loaded again it sounds.
- A GitHub build names the file `TrackerPlus_PLUGIN_TEST_<commit>.ptf`.
- The 8 steps and when to stop: **docs/tasks/plugin-diagnostic-checklist.md**. Second SD card, a project that may be lost.
- It is **not a guarantee of audio deadlines**; processor time and the data cache are exactly what the test is for.
- OXIDE and other engines that need sample storage: not begun in this stretch.

## 4. v1.27.0
| Workstream | State |
|---|---|
| **A Multisamples (TG-120)** | **Works:** up to 16 samples by key and velocity, root notes, a zones screen (Instrument Parameters, Shift + Tune), **Auto Map** from file names or by listening, velocity layers, same envelopes and filter for all. The samples stay ordinary instruments: no extra sample memory, sound and playback code unchanged. Kept in `patterns/twistedZones`, with the project, archives and backups; older firmware plays the first sample. Missing: recording a multisample from a synth by itself; a drawn keyboard |
| B Synth workflow | Not begun |
| C Mixing and effects | Not begun. The cost studies stand: live EQ needs about 400 B of ITC, 424 B are free with A |
| D Break Lab, Jungle | Not begun |
| E Portability | Frozen sounds in archives and Relink came with v1.26.0. Rest not begun |
| F CE 1.1.1 | Not begun; list below |

Not finished of Polyend's CE list: 001 (display transfer, partly), 006 (memory for plugins), 009 and 015 to 020 (plugins: test firmware only), 021, 022, 029, 032, 034 (partly), 051, 052 (partly), 033 (deferred).

## 5. Figures
| | ITC of 131,064 | DTC of 360,448 | OC of 32,768 | External RAM free |
|---|---|---|---|---|
| v1.26.0 | 130,408 (656 free) | 354,936 | 30,376 | 41.6 KB |
| v1.27.0 so far | 130,640 (**424 free**) | 354,976 | 30,376 | 36.4 KB |
| Plugin test | 129,792 | 359,720 (**728 free**) | 28,840 | 20 KB |

Stack: deepest 7,272 B, unchanged. Start-up check passes for all three. **Processor: no measurement on a Tracker exists for anything since v1.23.1.**

**ITC is the constraint for workstream C.** Ways out, in this order: move code that only the main loop uses (66 B left), build rarely used audio functions smaller, and only then an overlay or FlexRAM, which needs Jamie.

**Roadmap, 238 items:** released 102, hardware-verified 17, computer-tested 55, partly 15, in development 6, proposed 35, deferred 1, rejected 7. Three proposed items turned out to be done by later ones (TG-004, 006, 007).

## 6. Next
1. v1.27.0 A: draw the keyboard, record a multisample from a synth. 2. B: modulation overview, drawing envelopes, preset search for every synth. 3. D: groove and slice work. 4. ITC, before C. 5. F, item by item.

## 7. Decisions for Jamie
1. **One GitHub build of v1.26.0** (`release/1.26.0`, `80e220c7`), for the hardware test only.
2. **One separate GitHub build of the plugin test firmware** (`diag/plugins`, `dae70955`).

Hardware: docs/tasks/release-1.26.0-checklist.md, 18 checks in one session for v1.25.0 and v1.26.0 together.
