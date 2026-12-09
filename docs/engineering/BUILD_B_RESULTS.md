# Build B on hardware: results and assessment

Firmware: `TrackerPlus_DIAG_d3eacc3.ptf`, SHA-256 `aec9d6c7571457f7dc110e4e0c81a04adfbe2183aaefa09b849fe8e17bbe17e5`.
Source of the figures: the owner's run, as relayed in the Build B results note. The raw `/TwistedPerf.txt` and `/TwistedCrash.txt` have not been supplied.

## Outcome
- Boots and plays projects. With Build A, this supports the IR-013 diagnosis (external RAM touched before its controller was set up).
- Crashes when new synth instruments are selected: two faults, both from a damaged heap (TWP-067). Cause not found.

## First physical CPU baseline (three sessions)
| Session | Mean | Peak |
|---|---|---|
| 1 | 59.8% | 82.1% |
| 2 | 66.2% | 86.9% |
| 3 | 64.4% | 95.3% |

- Smallest peak headroom: 4.7%. The 80% peak ceiling is exceeded in all three sessions.
- CRAFTY: mean 32.78% of the audio callback budget.
- Audio interrupt held off for up to 244,878.6 us (TWP-068).
- These are measurements of unoptimised firmware with the profiler's own cost included. No optimisation has been measured on hardware yet.
- Conditions (project, voices, engines per session) are not recorded in the note, so the sessions are not comparable with each other or repeatable. The Build C benchmark exists for that.

## Fault addresses in the exact image (CI run 48190428871, image hash matched)
| Address | Function |
|---|---|
| pc `60176fe2` | `cDisplay::setControlValue(signed char, int)`, `display.cpp:850`: load of the virtual function through the control's first word |
| lr `601a4f59` | `cInstrumentEditor::showSynthPatchEditorScreen()`, `SynthPatchEditor.cpp:1153` (return from `setControlValue(bgLabel, 158)`) |
| pc `60213d3a` | `_mallinfo_r` (C library): read of the next free-list link |
| lr `602363c5` | `_sbrk`, left over from the call `_mallinfo_r` made just before the loop |

## Clock
The firmware sets 720 MHz itself (TWP-069). The profiler's figure comes from the clock registers after that change; a measurement against the audio clock is still to come.

## Decisions taken
- Build C stays on hold.
- No repeat of Build B is asked for. The existing evidence was usable.
- TWP-067 hardening is in the consolidated candidate; it goes to hardware with the next consolidated firmware, not as a separate test.
