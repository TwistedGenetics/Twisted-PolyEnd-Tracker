# Polyend CE 1.1.1, item by item (2 Jan 2027)
56 items. Evidence for each: `grep "CE-0xx" docs/DEVELOPMENT_REGISTER.md`, which wins where they differ.

| State | Items |
|---|---|
| **Fully integrated, released** (32) | 003, 004, 007, 008, 023 to 028, 030, 031, 035 to 050, 053 to 056 |
| **Superseded by our own, or not wanted** (7) | 002 and 005: our optimisations stay unless a better figure is measured. 010 to 014: CRAFTY, SUB2, REESE, JUNO and DX7 stay built in, with their numbers and sounds |
| **Partly** (10) | below |
| **In development, plugin branch only** (6) | 009 host, 015 PHZ, 016 OXIDE, 017 versions, 019 compatibility and processor figures, 020 updates and recovery. None goes into production before the plugin test on a Tracker |
| **Deferred** (1) | 033, help texts and fonts on the card: no benefit shown, and a card without them would show nothing |

## Partly: what is there, what is left
| Item | There | Left |
|---|---|---|
| 001 display | Polyend's rework without its 96 KB of sample memory; runs on the Tracker | its speed, measured |
| 006 memory | plugins take free sample memory only while loaded | the hardware test |
| 018 missing plugins | part silent, told, patch and name kept | the hardware test |
| 021 preset browser | CRAFTY Library; kinds, favourites and steps on every synth's own list | one browser over all synths |
| 022 wavetables and samples | CRAFTY's file index, missing ones told and found again | samples in the same index |
| 029 subfolders | effects, themes, fonts, DX7 banks | patch lists of the factory synths, CRAFTY folder |
| 032 card versions | CRAFTY library older than the firmware is told | effects, themes, fonts |
| 034 large folders | 499 files in one list, opened again at once. Polyend: 8,192 | longer lists: needs external RAM, v1.27.0 has 36 KB free |
| 051 volume and microtiming lanes | merged in the base we use | a look on the screen |
| 052 volume lane commands | !OFF in the volume lane (D5) | Polyend's change to V, Roll and Random Volume is not taken: it would change existing projects |
