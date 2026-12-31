# v1.24.0: candidate for engineering review (31 Dec 2026)
**State: for ChatGPT's review. Not built on GitHub, not published, not merged. Nothing here has run on a Tracker.** Tracker+ only. It gets its last commit after Jamie's 12 steps on v1.23.0, with whatever they find.

| | |
|---|---|
| Branch | `release/1.24.0` `8863259d` |
| Firmware source | `754f0c3d` (`feature/milestone-11`): v1.23.0 `29d76f2c` + Milestone 10 `69a2d7a9` + Milestone 11 |
| Compared with | v1.22.0, the last published. If v1.23.0 is published first, `tools/release/accepted.sh` changes to it |

## Milestone 11: new since your review of `69a2d7a9`
| Item | What | Evidence |
|---|---|---|
| **CRAFTY search** (TG-106) | No limit any more. Up to 1,024 results on a page, the list goes on past both ends, `Found 2/3: reese`, and a message with the total. Another page is searched again, so it needs no memory; the page itself is in shared work memory | 2,500 matches: each one once, in order; back and forth; loading from page 2 |
| **Backup** (TG-005) | Power cut after every written sector, and again during the next start: whole or absent, nothing else touched. Any free space from 0 to 60 clusters: whole or refused. 1,000 backups; then a clear message | 1,786 cuts for two backup cases; all 11,871 of the File Manager pass |
| | **Numbering corrected:** a deleted number was used again, so the newest copy could have a low number. Now the highest is the newest | tested |
| | **Fault found, also in v1.23.0:** if the card failed for a moment and could then not delete the unfinished copy, the note about it was erased and a folder `~COPYING.TMP` stayed. No user data is lost. The note now stays until the folder is gone, at the latest at the next start | card failing at each write, FAT32 and exFAT |
| **Drum recognition** (TG-014) | A slice is now compared with the others of its break and with the 20 ms before it. A much harder set of made-up breaks (hats over drums, tails, room, dull, overdriven) showed the version you reviewed right for only **64 %** of slices. Now **99 %** on breaks it was not fitted to | 2,000 breaks; `tools/fx/fit_break_drums.py`. **Still no real break** |
| **Beats** (TG-030) | Every second take ends each four bars with a fill | tested |

Milestone 10 itself: docs/tasks/milestone-10.md.

## Memory and speed
| | v1.23.0 | v1.24.0 | Free |
|---|---|---|---|
| ITC | 129,792 | 129,792 B; same functions, no new call into flash | 1,272 B |
| DTC | 358,440 | 358,440 B | **2,008 B, the next limit** |
| OC RAM | 28,840 | 28,840 B | 3,928 B |
| External RAM, program part | 67,076,708 | 67,086,484 B (+9.5 KB) | 22 KB |
| Sample memory | | unchanged | |
| Deepest CRAFTY library stack | 7,264 | 7,272 B: exactly the accepted exception | 0 |

Nothing new runs in the audio interrupt. The live Akaizer and all project formats are unchanged.

## Checks
- Mandatory suite: **55 of 55**. Tracker+ and Mini build. Start-up audit: pass.
- Release tools' own tests pass. Whole packaging step on the local build: **14 of 14**, against v1.22.0's real files (their download replaced by a stand-in here).
- Manual, release notes and changelog are updated.

## Please look at
1. The backup fault above: does it need a fix in v1.23.0? **My view: no**, a leftover folder, no loss.
2. The CRAFTY library stack: no room left under the exception. The next function there has to save elsewhere.
3. Plugin host: docs/tasks/psyn-prototype.md, "31 Dec: my own second check". Not part of v1.24.0.

## Hardware checklist, after v1.23.0 is accepted
| | Do | Right when |
|---|---|---|
| 1 | Install, restart, play a busy project for 3 minutes | Config > Firmware shows 1.24.0; it sounds as before |
| 2 | Break Lab with a real Amen or Think break | Most markers have the right colour. Please note how many slices are wrong, and of how many |
| 3 | **Write Beat** three times on an empty track of 64 steps | Three takes; the second ends with a fill |
| 4 | **Layer:** a second break, then a single kick. Play, **Save New** | The new instrument sounds the same |
| 5 | **Shift + Finetune** on a bass sample | C plays a C |
| 6 | CRAFTY library, **Search** "reese", then "a" | Results within a few seconds; "a" goes on past the end of the list |
| 7 | **Back Up Project** twice; open the second backup | `Name` and `Name_1`; it sounds the same |
| 8 | Random Slices, Ratchets, Revert | You hear the change, Revert brings it back |
| 9 | The five new effects, once each | They finish and sound useful |
