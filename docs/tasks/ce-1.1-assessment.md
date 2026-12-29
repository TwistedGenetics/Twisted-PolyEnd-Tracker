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
| `c476ce18`, `1e9a9e55` late pattern | Decision D2 |
| `cc533037`, `8b935540`, `d8b68fee`, `db397a4f`, `53a878ed` volume OFF, stereo start, radio, USB audio | Next batch: conflicts to work through |
| `02387867` audio review and voice sleep | Overlaps our own optimisations: with CE-002 |
| `1da03cfa` Analog Kick | Decision D3 |
| The other eight | Not needed: 2 Original Tracker only, 4 for features we don't have, 1 removes unused code, 1 already covered (`09013dbd`) |

## Decisions
- **D1 (ChatGPT, then Jamie): the plugin host.** Recommended: Route 1 now, Route 2 as a prototype. Jamie has to say whether any sample memory may be given up for plugins; without that, only a version that takes none.
- **D2 (Jamie): the next song pattern isn't loaded in time.** Today the old notes play under the new pattern's number and can be saved over it. Polyend stops playback. **Recommended: repeat the current pattern until the next is ready**, and load earlier (about 200 ms).
- **D3 (Jamie): Analog Kick effect.** Polyend removes a click at the end, but the whole decay gets shorter. Left out; recommended: fade only the last few milliseconds.
- **D4 (Jamie): which TG items are approved.** The programme names the areas, the roadmap says entries are not automatically approved. Recommended first set, all offline or display only: Break Lab core TG-011 to 013, 016, 017, 019, 021, 028; sampling TG-034, 037 to 039, 044; clean-up tools TG-064 to 068.
