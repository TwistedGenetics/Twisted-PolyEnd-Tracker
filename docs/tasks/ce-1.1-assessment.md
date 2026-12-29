# CE 1.1.1 against Twisted v1.21.0: assessment and plan (29 Dec 2026)

For ChatGPT's review. Compared in source: Polyend `v1.1.0` (`73c63ff1`) and `v1.1.1` (`767e39f7`, one Original Tracker USB fix, 15 Dec) with our `5a2c6ed` (firmware as `fc60c05`). Common base: `1343677`, 8 Nov 2026. **Pinned release: v1.1.1.**

## Result
**A straight merge is not safe.** 163 Polyend commits, 85 conflicts, 101 files changed by both sides. Four of them touch the protections:

| Finding | Effect if merged as it is |
|---|---|
| **Synth numbers clash.** Polyend's PHZ is number 10. In every Twisted project 10 is CRAFTY. Its new list also reserves 9, 11 and 12: our REESE, SUB, JUNO | A CRAFTY part could open as PHZ, or the other way round |
| **Sample memory.** CE takes a fixed 6 MB for plugins and synth samples | About 58.6 MB down to about 52.4 MB with our synths kept |
| **Stock synths become files on the card.** ACD, FAT, VAP, WTFM, PERC, DIRT are new closed `.psyn` files; the libraries we link now are gone | No stock synths without the card files; their sound may differ and would have to be compared. Licence: free use on Polyend hardware, never sold |
| **Card layout and project version 18.** Effects, themes, patches and settings move to `/System`. v1.21.0 opens a version 18 project without a warning | Going back needs a backup; needs a safe migration (CE-024) |

Not a problem: the 720 MHz clock is unchanged; the pattern and instrument formats are the same; version 18 only adds the track count. CE has no Akaizer mode and neither of our two step commands; the source of both must be carried over.

## Plan
**Route 1, started: bring over what is safe, on our own base.** Fixes first, then features that stand alone (CE-038 to 047, 049, 050, 052, 053). Keeps sound, memory, card layout and project format.

**Route 2, only after D1: the plugin host as a prototype.** Our synths stay built in; PHZ gets another number inside our firmware; the plugin memory is taken only when a plugin is used, if that proves possible. Not merged until old projects are shown to open identically.

## Done so far: `feature/ce-1.1-port`
90 of Polyend's 107 fix commits, each with its original author and commit number. 81 applied as they are (one taken out again, D3); 10 were adapted to our song loops, fast browser, glide code and Crop to New.
- **Freeze risk, also in v1.20.1 and v1.21.0 (TWP-080):** near the end of a pattern in a song, the audio interrupt could finish an autosave on the SD card itself. That can hang the Tracker, or change the autosave's state. It needs an autosave of sample data at a pattern boundary. Never reported by the owner. Fixed here.
- Other faults fixed that our source had: deleting a slot of a full 255-slot song; folders with "(120-140 BPM)" in the name; memory writes past the end on sample import, multi-file import and "Delete unused"; heap use in the audio interrupt during WAV preview.
- **2.9 ms less output latency (CE-004):** the output is taken after the final mix instead of one block later. The samples are the same. Expected from the code, not measured.
- Undo in the Sample Editor puts back mono or stereo.
- Audio changes otherwise act only on values outside the valid range, or on very short grains.

| Check on `c0e6eef` (local builds, no GitHub run) | Result |
|---|---|
| Mandatory tests | 21 of 21 pass; 0 audio differences in CRAFTY, JUNO, REESE, SUB, mixer and sample voices on the emulated processor |
| Fast RAM (ITC) | 127,904 of 131,064 B: 88 B more than v1.21.0; no new calls into flash |
| Stack, sample memory, other RAM | 7,272 B, unchanged; sample memory unchanged; DTC 20 B more |
| Project, pattern, instrument formats | Unchanged |
| On the Tracker | **Not tested. No package made** |

The local compiler gave the same ITC size for v1.21.0's source as GitHub's did.

## Not ported yet
| Commits | Why |
|---|---|
| `cc533037` volume OFF | Decision D5 |
| `8b935540` stereo start | Decision D6. Builds on `02387867`, which we don't have |
| `53a878ed` steadier USB recording | Decision D7 |
| `02387867` audio review and voice sleep | Overlaps our own optimisations: with CE-002. Its USB part is in |
| `1da03cfa` Analog Kick, `c476ce18`, `1e9a9e55` late pattern | Replaced by our own versions, D3 and D2 |
| The other eight | Not needed: 2 Original Tracker only, 4 for features we don't have, 1 removes unused code, 1 already covered (`09013dbd`) |

Added on `feature/milestone-1`: `07265ce2` and `d8b68fee` (radio), `db397a4f` (line out comes back after USB audio is unplugged).

## Decisions
**D1 to D4 were approved by Jamie on 29 Dec**: plugin host as a separate prototype that takes no sample memory; repeat the pattern when the next isn't ready; fade only the end of Analog Kick; build the 18 TG items.

**Ruled on 29 Dec, 14:54:**
- **D5 approved, built** on `feature/milestone-2`: only `!OFF` in the volume lane. Volume, Random Volume and Roll are unchanged. Not taken from Polyend: `!OFF` also ending a V effect.
- **D7 deferred:** USB recording buffer.

**Ruled on 29 Dec, 15:45:**
- **D8 approved**, with conditions (TASK.md). Result so far: docs/tasks/psyn-prototype.md.
- **D6 approved, built on `feature/milestone-2`: stereo samples, left and right started together. Measured** (`tools/perf/stereo`, the real player code on an emulated processor; how often it happens on a Tracker was not measured):

| | Present | Polyend's fix |
|---|---|---|
| Songs, 70 retrigger cases, 7 play modes | left = right | the same, sample for sample |
| Pad or MIDI note, audio interrupt during the start (8 places tried) | right side 128 samples (2.9 ms) late in 2 of 8 first notes, 1 of 8 retriggers | never late |
| Level when summed to mono, worst case | 3.9 dB lower | not lowered |

Songs do not change at all; only pad and MIDI notes gain. Both facts are now mandatory tests (`tools/perf/stereo/run_stereo.sh`).

Built differently from Polyend's: they made every audio-interrupt switch in the firmware count, so that one missing "on" anywhere would silence the Tracker. Ours holds the interrupt off only round the start and stop of the two sides.
