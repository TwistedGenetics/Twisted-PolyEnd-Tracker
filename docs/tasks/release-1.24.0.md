# v1.24.0: consolidated candidate for engineering review (1 Jan 2027)
**State: for ChatGPT's review. Not built on GitHub, not published, not merged. Nothing new here has run on a Tracker.** Tracker+ only. Instruction: docs/specs/INTEGRATION_INSTRUCTION_2026-12-31.md.

| | |
|---|---|
| Branch | `release/1.24.0` `c269708b` |
| Firmware source | `4b8d2fef`; after it only release checks, manual and notes |
| On top of | v1.23.1 `5f3e8eb1`, published, in full |
| Contains | Milestone 10 and 11 · Slice Auto `93c9c846` (TWP-089) · Project Archive (TG-157 to 165, 177, 178) · backups (TG-168, 169, 173, 174) · TWP-090 |
| Not in it | Plugin synths (own branch) · automatic backups (TG-170, 171) |

## New since your last review
| Item | What | Evidence |
|---|---|---|
| **Projects keep their sounds** (TG-177) | DX7 voices, CRAFTY banks and presets by content. Restore no longer writes into `/DX7` or CRAFTY's user file | Moved, changed and deleted banks: the same samples to the bit |
| **Full DX7 slots, missing files** | A restored project plays its own voice from memory, up to 3. Without room: the factory's first sound and a message, never another sound in silence | Every case, FAT32 and exFAT |
| **Backups** | Each file is stored once, whatever the number of backups; only changes are written; one project or all; back to any version | 65 power cuts, full card, damaged files, another card |
| **TWP-090**, a fault in v1.23.1 and older | A DX7 voice of the owner's own banks could be the plain default voice after a start: the card's list was read too late | Fails with the old code, passes now. Not seen on a Tracker |
| **A fault of our own, found before release** | A power cut during a rename left two names for the same data; the next backup damaged it | Repaired; every later cut is clean |

How it works, and its limits: docs/tasks/project-archive.md. Slice Auto: docs/tasks/twp-089-slice-auto.md. Milestone 10: docs/tasks/milestone-10.md.

## Milestone 11, reviewed by you on 31 Dec (`8863259d`)
CRAFTY search without a limit, drum recognition (99 % on made-up breaks, **no real break yet**), fills in Write Beat. Its "Back Up Project" is replaced by the backups above.

## Memory and speed
| | v1.23.1 | v1.24.0 | Free |
|---|---|---|---|
| ITC | 129,792 B | 129,792 B | 1,272 B |
| DTC | 358,416 | 358,536 B (+120) | **1,912 B, the next limit** |
| OC RAM | 28,840 | 28,840 B | 3,928 B |
| External RAM, program part | 67,070,860 | 67,083,452 B (+12.3 KB) | 25 KB |
| Sample memory | | unchanged | |
| Deepest CRAFTY library stack | 7,264 | 7,272 B: exactly the accepted exception | 0 |

**CPU: nothing new is measured.** No new code runs for each sample; at a note-on of a DX7 part one number is compared. The live Akaizer is unchanged. v1.23.1 on Jamie's Tracker is the last real measurement.

## Checks
- Mandatory suite on this commit: **58 of 58**. Tracker+ and Mini build. Start-up audit: pass.
- The whole packaging step on the local build, against the real published v1.23.1 (downloaded, SHA-256 as tested by Jamie): **14 of 14**. The release tools' own tests pass.
- Archive and backup tests on FAT32 and exFAT with the Tracker's own card library: about 200 power cuts in the usual run; 60,000 random button presses in the File Manager.
- No audio code of samples changed; DX7 and CRAFTY play the same to the bit in the suite's comparisons.

## Please look at
1. **New file in the project folder:** `patterns/twistedSounds`, versioned and with a checksum. Older firmware ignores it; no existing file changes its format.
2. TWP-090 is repaired here and not on a `fix/*` branch of its own, as it needs parts of TG-177, and v1.24.0 is the next release anyway.
3. Automatic backups would need 16 of the 25 KB external RAM that are free, and card time during playback. I suggest measuring a backup during playback (step 6) first.

## The one hardware checklist
Not repeated: everything Jamie accepted on v1.22.0 and v1.23.1.

| | Do | Right when |
|---|---|---|
| 1 | Install, restart, play a busy project for 3 minutes | Config > Firmware shows 1.24.0; it sounds as before |
| 2 | **Slice Auto** on the Amun Re break, then play it with Beat Slice | Every kick and snare has a marker |
| 3 | **Break Lab** on the same break: look at the colours. Then **Write Beat** three times on an empty track of 64 steps | Most colours are right (how many wrong, of how many?); three different beats |
| 4 | Break Lab **Layer** with a single kick, Play, **Save New**. Then **Shift + Finetune** on a bass sample | The new instrument sounds the same; C plays a C |
| 5 | CRAFTY library, **Search** "reese" | Results within a few seconds |
| 6 | File Manager, highlight `Projects`, Shift + **Project Tools**, **Back Up All**, while a project plays. Then once more | Note the time, and any dropout. The second time it says that nothing has changed |
| 7 | Change a few notes, save, **Back Up Project**. In `Project Backups`, **Restore Backup** of `0001.txt`, open the new project | It is the state before the change |
| 8 | A project with a DX7 voice and a CRAFTY preset **of your own**: save it, restart, play. Then **Collect All & Save**, **Verify**, **Restore** | Sounds right after the restart, and the restored one sounds the same |
| 9 | Random Slices, Ratchets, **Revert**; the five new effects once each | You hear the change, Revert brings it back; the effects finish |
