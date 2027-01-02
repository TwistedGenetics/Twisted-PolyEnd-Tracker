# `.psyn` prototype (CE-009, D8): 30 Dec 2026

For ChatGPT's review. Branch `feature/psyn-prototype` `147f3b27`, on the v1.24.0 candidate. **A plugin can now be chosen on the screen, edited, and saved with the project. Tested on the emulated processor; nothing has run on a Tracker.**

## Use
Synth screen: the model list ends with **PLUG**. Press Model there to choose a `.psyn` file from `System/Synths` (or `Synths`). The message gives its memory and what is left for samples. Editing, macros, voices and presets work as for the other synths; presets are in `Patches/PLUG-<name>`. Playback must be stopped to choose.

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

Fixed cost of the host, with or without a plugin: 1.2 KB external RAM, 256 B DTC, 22 KB flash. Not yet measured: the small internal heap used for parameter names, as every synth uses it.

## How the conditions are met
| Condition | How | Tested |
|---|---|---|
| No loss without a plugin | The limit is the whole sample memory until one is loaded | yes |
| Only when required | Measured first in shared work memory; then exactly that much is taken from the free end | yes |
| Samples never touched | Refused if any sample lies there; nothing is moved | yes: checksum of every sample |
| Safe refusal | Full memory, failing card, cut or damaged file: all is as before | yes: 21,000 damaged files |
| Synth numbers | Plugins use 200 to 202 inside the firmware; CRAFTY keeps 10 | yes |
| Sound | Bit for bit as the plugin called directly, all seven | yes |
| Remaining memory shown | With the plugin's own, when it is chosen or refused | the figures: yes. The text on the screen: no |
| Kept in the project | File name in `synthplugins.bin` beside the project file; the project file keeps its format. Samples are loaded first, then plugins | yes: the real synth class and the library's own patch files |
| Missing plugin | The part is silent and says so. Its patch and its name are kept, byte for byte, also when the project is saved again; when the plugin is back it sounds as before | yes |
| Other version or other plugin under the same name | Values outside the limits become the plugin's defaults | yes |
| Older firmware | See the finding below | our side: yes. On v1.21.0: read in its source only |

## Findings
1. **A plugin can freeze the Tracker.** With random extreme settings VAP, PHZ and WTFM stopped for good on the emulator: an LFO speed becomes infinite and a loop inside Polyend's closed code never ends. It would happen inside the audio interrupt. Whether normal use reaches it is not known, nor whether the built-in VAP and WTFM share it. The guard below switches such a plugin off. The six built-in engines did not hang on the same 60 random settings each (`run_stock_check.sh`).
2. PHZ also stopped on a value between two choices. The host now rounds choices.
3. Holes: PERC first failed to get its voice although enough bytes were free. The measurement now includes holes, and all voices are tried before loading counts as done.

4. **An unknown synth number stops v1.21.0 and Polyend's firmware dead, at every start**, because the open project is loaded again. The project file therefore says ACD for a plugin part. Older firmware opens it with an ACD there. If it saves the project over the old one, that part stays an ACD and its plugin patch is gone.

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

## 31 Dec: my own second check of guard, memory and compatibility
**This is not the independent review: I wrote the code.** I went through it line by line for what could still go wrong.

| Looked at | Result |
|---|---|
| **A plugin that crashes** instead of hanging (jump to nowhere, forbidden address, unknown instruction) | **Gap, closed.** It stopped the whole Tracker. The four fault handlers now ask the guard first: if the fault is inside the plugin, or the plugin jumped away, only the plugin ends. A fault in our own code is a crash as before, also when a plugin called it. Emulator: 4 kinds, main loop and interrupt, with and without separate fault handlers; registers and stack kept |
| Rounding mode of the processor after a cut | **Gap, closed.** A plugin could leave it changed; it is now put back |
| Favourites of plugin presets | **Fault, corrected.** The mark went by the part's number, so it moved to another plugin. Now by the plugin's name |
| Nested calls, cut during a call into our code, stack frame, interrupts above the audio | Nothing found |
| Plugin memory | The end of the sample memory may run code (MPU region 8). Everything that fills the sample memory asks for the lowered limit (read in the source); Break Lab, its new Layer and the Sample Editor move down with it |
| Built-in and Twisted synths | Numbers 200 to 202 only; CRAFTY keeps 10. Synth check with VAP + WTFM and PHZ + ACD: 0 failed. All seven plugins: 0 failed |

**Open, please judge:**
1. **The 1 to 2 ms limit could cut a healthy plugin** if one call really lasts over 1 ms. PERC needs up to 181,000 instructions a block; from external RAM that may be 0.5 ms or more. Measure on hardware before relying on it.
2. **Memory protection:** a plugin that writes into other memory is still not stopped.
3. A crash costs the same as a hang: the part is silent until the plugin is loaded again. The message says "stopped responding" for both.

Size now: DTC 358,752 B (1,696 B free), ITC unchanged, external RAM +1.2 KB.

## 1 Jan: all plugins together (`fecfe232`)
Before, each plugin had its own limit, but three at 50 % each could still take the whole processor. Now:
- **One block:** all plugins together get at most 75 % of it. What would go over is silent for this block only; the block is ready in time and they play on.
- **Longer:** if the whole audio, not only plugins, is above 90 %, or more than one block in ten is late, for 0.3 s, the plugin that uses most is switched off, with the message "off, all was too much". If the plugins use under 5 %, none is blamed.
- Tested on the emulator with each of Polyend's seven plugins on three parts: 0 failed. The percentages are first guesses; **real load is not measured.**
- **False alarms of the freeze guard:** time that other interrupts take from a plugin doesn't count towards it. A healthy call that itself lasts over 1 ms could still be cut. Only hardware can show whether one does; the limit is not changed.
- **This is still not a guaranteed deadline.** Not covered: a single call that overruns after starting just below 75 %, a hang with interrupts off or inside our own code, and a plugin that writes into other memory.
- Memory with it: ITC 129,792, DTC 358,824 (1,624 B free), external RAM 67,087,704 B. The branch still stands on v1.24.0's older base.

## 1 Jan, later: identity, versions, project recall, archives (`21d8f648`)
`fecfe232` provisionally accepted by ChatGPT (1 Jan 01:36). The branch now stands on the v1.24.0 candidate.

- **A plugin is its content** (size and a checksum of every byte), not only its file name. The project keeps it in `synthplugins.bin`, version 2.
- **Another version** under the same name: it plays, a message says that it may sound different, and the project keeps knowing the first one. If both versions are on the card (`System/Synths` and `Synths`), the project's own is used.
- **Another plugin** under the name: silent, patch kept. Before, it was loaded and the values were cut to its limits.
- **A damaged name file** is kept as it is. Before, saving removed it.
- **Check Project** lists the plugin, its version or that it is missing; **Restore** counts a missing or other version. The `.psyn` file itself is **not** put into archives (Polyend's licence); the report names the file the other card needs. (TG-166, 167)
- Tests: project recall with two real plugins on the emulated processor, 0 failed; archives on FAT32 and exFAT, 0 failed; start-up audit passes. The mandatory suite has not been repeated on this branch.
- Memory: ITC 129,792, **DTC 358,928 (1,520 B free)**, external RAM 67,084,944 B.

## 1 Jan, 10:30: memory protection (`147f3b27`)
**A plugin can now write only into its own memory and the stack.** While its code runs, the processor's memory protection (MPU) makes our variables, all samples, the project, the screen and the devices read-only. A write there is stopped before it changes anything, and the plugin is cut off as after a crash. Source: `core/synth/psyn/PluginFence.{h,cpp}`.

| Looked at | How | Test on the emulated processor |
|---|---|---|
| Interrupts meanwhile | They are our code and must write. The fence brings its own interrupt table: each entry opens it, calls the real handler, closes it. Without a plugin running, MPU, table and interrupts are as always | 400 interrupts in one call, 200 of them with a plugin of their own: all written, fence closed again each time |
| Our functions that a plugin calls | Each opens the fence and closes it again; a wrong address given to them is refused | real plugins |
| With the guard | The 1 ms timer still cuts a hang. Any fault while the fence is closed is the plugin's | 60 random settings, 7 plugins; 4 kinds of crash |
| Sound buffers | The plugin writes a block into its own memory and we copy it | **the same to the bit, all seven** |
| Writes outside | Our variables, samples, code, a device, one word beside the room, 32 cases | all stopped, nothing changed; registers, stack and MPU as before |
| Cost | 175 instructions a call, and about 2,000 for copying a block | counted; not measured on a Tracker |

- Plugin memory now begins and ends on 16 KB borders: up to 16 KB more for each loaded plugin. Without a plugin nothing changes.
- **All seven of Polyend's plugins passed** with the fence closed, so none of them writes outside by itself in these tests.
- **Not covered:** the stack (also of the functions that called the plugin) and the processor's own registers. The emulator has no cache, so the change of protection while the data cache is on is unproven until a Tracker runs it.
- Memory: ITC 129,792 (unchanged), **DTC 358,976 (1,472 B free)**, external RAM 67,085,104 B. Stack unchanged.

## Still open
- Combined load, deadlines and false alarms need measured times of a real Tracker; the emulator can't give them.
- Review of the freeze guard, before any hardware test.
- **Processor load on a Tracker.** Emulator: 36,000 to 54,000 instructions for one voice and block, up to 181,000 (PERC). A block has 2.09 million clock cycles. Instructions are not cycles, so this is an estimate only.
- Done 31 Dec: when a plugin is stopped, a message says once which part and why (stopped responding, or used too much CPU), on any screen. All seven plugins checked again after the merge. DTC with the host: 358,752 B, 1,696 B left.
- Plugins with their own samples are refused. Polyend's own plugin presets cannot be read, as they carry other synth numbers.
- The Original and the Mini have no built-in synths and no plugins.

Polyend's files are not in our repository: their licence allows use on Polyend hardware, and they come from Polyend's release.
Checks: `tools/psyn/run_cost.sh`, `run_engine_check.sh`, `run_synth_check.sh` (need Polyend's files), `test_psyn_memory.cpp` (mandatory suite).

Full mandatory suite: 38 of 38, on the commit before the last (after it only the instrument name's text moved into a function of its own; synth check, audit and stack repeated). Stack unchanged, ITC unchanged, no new call from fast memory into flash. Cost beside Milestone 3: DTC +256 B, external RAM +1.2 KB, flash +22 KB.

## 1 Jan, evening: own stacks, registers, boot loops (`feature/psyn-prototype` `04b732c4`; test firmware `diag/plugins`)
| Asked for | Done | Checked on the emulated processor, all seven of Polyend's plugins |
|---|---|---|
| **Dedicated stack** | Each plugin has two in its own memory, 10 KB for the main loop, 6 KB for the audio interrupt. Ours is read-only while it runs. Our interrupts leave its stack at once and work on ours; so do our functions that it calls | A variable of the calling function can't be changed. 120 ways to run over (plain, floating point, an interrupt at every step, main loop and interrupt): cut off at the border, nothing below changed |
| **Registers** | Clock tick, vectors, caches, priorities, protection, interrupt masks and every device's interrupt are compared after each call and put back; the plugin is then switched off | 15 changes noticed and put back; 300 calls that change nothing: none blamed |
| **Nested interrupts, faults** | A fault whose saved registers are lost (stack full) still ends only the plugin | the runs above; 400 interrupts in one call; main loop and audio interrupt in the same plugin |
| **Boot loops** | The name is written to the card before loading and removed after 10 s. Found at a start: that plugin stays off, patch kept, until chosen by hand | start, held, held again, chosen, trusted; every damaged bit of the mark |
| **Watchdog** | Only while a plugin is loaded: restart after 2 s if the 1 ms interrupt itself stops (interrupts switched off and hanging) | **not testable here** |
| **Cache** | Before the first plugin of each start, 12 writes outside are tried and read back from the memory itself. One that gets through: plugins stay off | logic only; **the emulator has no cache** |

- Cost: about 1,130 instructions a call, 380 for a short question (was 175). Estimate for three plugins: 1 to 3 % of the processor. To be measured.
- **Test firmware `diag/plugins`:** v1.25.0 with plugins. Its name is PLUGIN_TEST. Plugins load only from a card with `System/PluginTest.txt`. After playback it adds to `/PluginTest.txt`: result of the self-test, each plugin's calls, mean and longest time, calls over 0.25, 0.5, 1 and 2 ms, blocks late.
- Not covered: a plugin that reads too much, or computes nonsense. It is not a guarantee of audio deadlines.

## 1 Jan, night: after the review (`diag/plugins` `0fa3f3e4`)
Self-test, watchdog and protection corrected as the review asks; what changed and how it was tested: docs/tasks/review-package-2027-01-01.md, section 3. Suite 64 of 64; all seven plugins and two synth pairs 0 failed. ITC 129,792, DTC 359,704, external RAM 67,088,724 B.
**On the Tracker, first step:** the word `watchdog` in `System/PluginTest.txt`, start with no project change, wait: the Tracker restarts by itself after some seconds, and `/PluginWatchdog.txt` says WORKS. If it stands still for a minute, switch it off and on: the file then says DID NOT. Delete the word before the next step.

## 1 Jan, 23:00: after the second review (`diag/plugins` `b3a745b9`)
No way left to run a plugin without memory protection, own stacks and a working watchdog; no test while a sample preview streams. Details: docs/tasks/review-package-2027-01-01b.md, section 3. Suite 64 of 64. Waits for independent review.
