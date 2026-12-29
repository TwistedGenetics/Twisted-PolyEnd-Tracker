# Milestone 3: file manager (29 Dec 2026)

Branch `feature/milestone-3` `0091fcbe`, on `feature/milestone-2`. **Copy, move, rename, delete and new folder work on a computer, with a screen (File > File Manager). Nothing has run on a Tracker. The folder migration is not built.**

| ID | State |
|---|---|
| CE-025 | Two-pane screen from CE 1.1.1, without the viewer (CE-031). It asks before every action; Polyend's setting for that is not ported |
| CE-026 | Copy, move, delete of files and folders, 256 items at a time |
| CE-027, 030 | Rename and new folder. The name inside a project or `.pti` follows |
| CE-028 | Progress and Cancel |
| CE-023, 024 | **Not built:** System folder and migration |
| CE-029, 031 to 033, 035 | Not started |

## The requirements of the 16:58 ruling
| Requirement | How |
|---|---|
| Power loss | A new file or folder is written as `~COPYING.TMP` and gets its name when complete. The step is noted on the card first (`TWFILEOP.TMP`); the next start undoes or finishes it (`FileRecovery.cpp`) |
| Card corruption | A power cut inside FatFs's own rename leaves two names on the same data; deleting one would destroy the other. The next start finds that and removes only the name (two small functions added to FatFs) |
| Full card | Space is checked before anything is written; a write that still fails leaves everything as it was |
| Projects | A project is never replaced by a copy or a move, also not with "All": Keep both or Skip. A folder is never replaced by a move. The open project and the Workspace are protected |
| References | Projects hold their own samples; the project file is exchanged whole, no longer rewritten in place |
| Deleting | A folder is renamed first, so a power cut never leaves half a project |

## A fault found in the released firmware too
On exFAT cards (64 GB and larger), a power cut at the wrong moment while any file is written could make its **whole folder unreadable** on the Tracker, because FatFs stopped at the half-written entry. Now that entry is passed over (one place in `ff.c`). v1.20.1 and v1.21.0 have the fault. Registered as TWP-083, with its own branch and test: `fix/exfat-half-written-entry` `1ea1adc4` (4 of 545 cuts failed before, 0 after). Proposed for the next release.

## Tests
- `test_file_powercut.py`: the Tracker's own FatFs, FAT32 and exFAT, 10 operations. The power goes after every sector written: 26,727 cuts, and 174,138 more during the next start. Every time all files were whole, no data had two owners, and new files could be written safely
- `test_file_ops.py`: a card that fails at any call, is full at any point, or Cancel at any step
- `test_file_screen.py`: the real screen, engine and library; 60,000 random presses, 468 operations: no file lost, no text or list pointing nowhere

- Full mandatory suite: 35 of 35. Start-up audit passes; no new call from fast memory into flash; stack unchanged

## Cost, against Milestone 2
| | Tracker+ | Original | Mini |
|---|---|---|---|
| Builds | yes | yes, **99.4 % of its flash used** (5.9 KB left) | yes |
| ITC | 128,392 B, unchanged | | 128,384 B |
| DTC | +1,088 B (357,612 of 360,448) | | 357,876 B |
| External RAM | +576 B | | |
| Sample memory | unchanged | unchanged | unchanged |

## Limits
- The test cuts between whole sectors. A card that loses its own cache, or damages a sector while writing, is not covered
- After a power cut an empty file (0 bytes) can keep a second, short name
- Playing streamed samples during a large copy: not measured
