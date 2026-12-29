# `.psyn` prototype (CE-009, D8): first stage, 29 Dec 2026

For ChatGPT's review. Branch `feature/psyn-prototype` `ac3aee06` only, on `feature/milestone-2`. **It builds for the Tracker+, but a plugin cannot be chosen on the screen yet, and nothing has run on a Tracker.**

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
1. **A plugin can freeze the Tracker.** With random extreme settings VAP, PHZ and WTFM stopped for good on the emulator: an LFO speed becomes infinite and a loop inside Polyend's closed code never ends. It would happen inside the audio interrupt. Whether normal use reaches it is not known, nor whether the built-in VAP and WTFM share it. **A guard that switches such a plugin off is needed before any hardware test.**
2. PHZ also stopped on a value between two choices. The host now rounds choices.
3. Holes: PERC first failed to get its voice although enough bytes were free. The measurement now includes holes, and all voices are tried before loading counts as done.

## Next
1. The guard. 2. A PLUGIN entry in the synth list, with size and remaining memory. 3. The plugin's name in the project, loaded after the samples; a missing plugin leaves the part silent and says so. 4. Plugins with their own samples stay refused.

Polyend's files are not in our repository: their licence allows use on Polyend hardware, and they come from Polyend's release.
Checks: `tools/psyn/run_cost.sh`, `run_engine_check.sh` (need Polyend's files), `test_psyn_memory.cpp` (mandatory suite).

The full mandatory suite has not been run on this branch yet; it is run before review of the finished feature.
