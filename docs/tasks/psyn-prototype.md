# `.psyn` prototype (CE-009, D8): engine and freeze guard, 29 Dec 2026

For ChatGPT's review. Branch `feature/psyn-prototype` `ec439cb5` only, on `feature/milestone-2`. **It builds for the Tracker+, but a plugin cannot be chosen on the screen yet, and nothing has run on a Tracker.**

## Memory of each plugin
Measured with Polyend's own files, the firmware's compiler and an emulated processor. "Needed" covers code, tables, all voices, holes between blocks and 4 KB to spare.

| Plugin | Voices | Program | Needed in sample memory | Share of 58.6 MB |
|---|---|---|---|---|
| ACD | 8 | 76.5 KB | 95 KB | 0.16 % |
| DIRT | 8 | 81.5 KB | 100 KB | 0.17 % |
| FAT | 8 | 73.9 KB | 102 KB | 0.17 % |
| PERC | 1 | 111.7 KB | 132 KB | 0.22 % |
| VAP | 8 | 104.4 KB | 126 KB | 0.21 % |
| WTFM | 8 | 132.3 KB | 154 KB | 0.26 % |
| PHZ | 8 | 151.4 KB | 174 KB | 0.29 % |

Fixed cost of the host, with or without a plugin: 1 KB external RAM, 8 B DTC, 6.4 KB flash. Not yet measured: the small internal heap used for parameter names, as every synth uses it.

## How the conditions are met
| Condition | How | Tested |
|---|---|---|
| No loss without a plugin | The limit is the whole sample memory until one is loaded | yes |
| Only when required | Measured first in shared work memory; then exactly that much is taken from the free end | yes |
| Samples never touched | Refused if any sample lies there; nothing is moved | yes: checksum of every sample |
| Safe refusal | Full memory, failing card, cut or damaged file: all is as before | yes: 21,000 damaged files |
| Synth numbers | Plugins use 200 to 202 inside the firmware; CRAFTY keeps 10 | yes |
| Sound | Bit for bit as the plugin called directly, all seven | yes |
| Remaining memory shown | The figure exists (`sampleMemoryFree()`); **no screen yet** | no |
| Kept in the project | **Not done.** A project cannot name its plugin yet | no |

## Findings
1. **A plugin can freeze the Tracker.** With random extreme settings VAP, PHZ and WTFM stopped for good on the emulator: an LFO speed becomes infinite and a loop inside Polyend's closed code never ends. It would happen inside the audio interrupt. Whether normal use reaches it is not known, nor whether the built-in VAP and WTFM share it. The guard below switches such a plugin off. The six built-in engines did not hang on the same 60 random settings each (`run_stock_check.sh`).
2. PHZ also stopped on a value between two choices. The host now rounds choices.
3. Holes: PERC first failed to get its voice although enough bytes were free. The measurement now includes holes, and all voices are tried before loading counts as done.

## Freeze guard: for independent review
**Not reviewed yet: no hardware test and no production use before that** (ruling of 29 Dec, 16:58). Source: `core/synth/psyn/PluginGuard.{h,cpp}`, `PsynEngine.cpp` (`call()`), one line in `TimeControl.cpp`.

| Question | Design | Test on the emulator, Polyend's seven files |
|---|---|---|
| Time limit | The 1 ms timer finds the processor inside the same call twice: cut after **1 to 2 ms**. A voice's block takes 0.1 to 0.3 ms, the audio block lasts 2.9 ms. The earlier 8 ms was wrong. From the main loop 20 ms | 69 real hangs (PHZ 22, VAP 24, WTFM 23 of 60 random settings each); longest call in the interrupt 2 ms |
| Is one block really kept? | Only if the rest of the block needs less than the time left. A Tracker near full load can lose one block, once | **Not measured; needs hardware** |
| Interrupts | The timer has priority 0 and can stop the audio interrupt (3). It changes only its own saved return address, and only when that lies inside the plugin's memory. The card, MIDI and our own code are never cut. Not covered: a plugin that hangs with interrupts switched off, or inside a function of ours that it called | Main loop and interrupt, and both hanging at the same time |
| Registers and stack | `twGuardEnter` keeps r4 to r11, d8 to d15 and the stack pointer; the cut returns through the same place | All compared after each of the 420 trials, cut or not |
| Half-filled buffer | The voice's output of that block is set to zero | That block and all later ones are silence |
| Repeated faults | The plugin is marked and never entered again, not even to delete its voices; its memory is given back only by closing it | Cut once; loaded afresh it plays; the other part's plugin plays on |
| Too slow without hanging | Over 60 % of the processor for 0.3 s: switched off | 20 to 27 % plays on, 66 to 85 % is switched off, with a clock turned up for the test. The 60 % is a first guess |

Sound with the guard: still bit for bit as the plugin called directly. ITC unchanged, DTC +8 B, start-up audit passes.
A cut can leave a click, and the part is silent until its plugin is loaded again. A plugin that writes over other memory is not stopped by this.

## Next
1. The review of the guard. 2. A PLUGIN entry in the synth list, with size and remaining memory. 3. The plugin's name in the project, loaded after the samples; a missing plugin leaves the part silent and says so. 4. Plugins with their own samples stay refused.

Polyend's files are not in our repository: their licence allows use on Polyend hardware, and they come from Polyend's release.
Checks: `tools/psyn/run_cost.sh`, `run_engine_check.sh` (need Polyend's files), `test_psyn_memory.cpp` (mandatory suite).

Full mandatory suite on `ec439cb5`: 33 of 33, start-up audit passes, stack unchanged, no new call from fast memory into flash.
