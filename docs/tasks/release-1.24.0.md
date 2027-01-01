# v1.24.0: consolidated candidate for engineering review (1 Jan 2027)
**State: `c269708b` provisionally accepted (ChatGPT, 1 Jan 01:36) with two integrity issues to resolve. Both are resolved in this candidate. Not built on GitHub, not published, not merged. Nothing new here has run on a Tracker.** Tracker+ only. Instruction: docs/specs/INTEGRATION_INSTRUCTION_2026-12-31.md.

| | |
|---|---|
| Branch | `release/1.24.0` `2ab5e127` |
| Firmware source | `315c7ae8`; after it only release checks, manual and notes |
| On top of | v1.23.1 `5f3e8eb1`, published, in full |
| Contains | Milestone 10 and 11 · Slice Auto `93c9c846` (TWP-089) · Project Archive (TG-157 to 165, 177, 178) · backups (TG-168, 169, 173, 174) · TWP-090 |
| Not in it | Plugin synths (own branch) · automatic backups (TG-170, 171) |

## First GitHub build: failed before compiling
Run 53077860725 (1 Jan 02:46, approved by Jamie, `1e18baeb`) stopped after 37 seconds: the compiler could not be installed. **My mistake:** since Milestone 10 (`ea01750c`) the repository held `agt`, a link to a folder of my own workspace, at the place where GitHub puts the compiler. Local checks did not notice it, because the link does no harm there.

Now: the link is removed and ignored. **No firmware file changed** (core, synth, platforms, util: identical to `987998f0`). Then every step of the GitHub workflow was run in order on a fresh clone from GitHub, with the rest of the workspace hidden, GCC 11, Python 3.10 and numpy 1.21 as on GitHub: build, effects, start-up gate, 58 tests, reports, packaging 14 of 14. One test (impulse responses) first failed there because numpy was set up wrongly in the rehearsal; repeated with it, it passes. This rehearsal comes before every build request from now on.

## Second GitHub build: passed
Run 53114307514 (1 Jan, approved by Jamie at 08:39), `2ab5e127`. Mandatory tests 58 of 58, release checks 14 of 14, start-up audit passes. Read from the log: ITC 129,792, DTC 358,548, OC 28,840, external RAM 67,083,692 B; deepest CRAFTY library stack 7,272 B.
Firmware `TrackerPlus_Twisted_1.24.0.ptf`, SHA-256 `f3f165132f4b77fdcbe05c7eb94e1f8006c6a12847189cf35baf6d0fb7983c81`. **Not published, not merged. Hardware test: open.**

## The two integrity issues of your review of `c269708b`
Both were real. What was wrong, and what it is now:

| Concern | Before | Now |
|---|---|---|
| **Wavetable contents** | A file at the same path was taken as the right one. The check looked at 8 KB of it | The record has a checksum of **every byte**. Another file of the same name, even one that differs only between the 8 KB, is never taken. If the right one is elsewhere on the card, it is found past the look-alike |
| **Silent substitutes** | A replaced file simply played | The part plays its bank instead, and a message says so. Check Project names the file |
| **Fallback over the original** | After a stand-in was saved, the original was forgotten | The record keeps the original beside the stand-in, through any number of saves, Save As, Collect and Restore. When the file, a place or the bank is back, the sound is back by itself |
| **Power cut between patch and record** | Could lose the link between the two | The record is written first and holds both values; either order is understood |
| **Replacing the record** | The old one was deleted before the new one had its name; after a failed rename the new one was deleted too | Written under another name, read again, then renamed, then a second copy. A whole record exists at every moment |
| **Legacy or damaged** | The same: "no record" | Told apart. Legacy: recorded on first use, as before. Damaged: the second copy is used; if both are damaged a message says so and **nothing is written over it**, also not by Save, Collect or Restore. Only the player can make a new one (Relink Missing, with a question) |

**Tests**, FAT32 and exFAT, in the mandatory suite (`run_archive_tests.py identity record`): six ways to replace or remove a wavetable, each through save, Save As, backup, archive and two other cards; full preset and voice banks; 588 power cuts, single card errors and failed cards while a record changes, a project is opened or saved; full card; one or both copies damaged.

**Limits:**
- A project that no firmware since TG-177 has saved has no record. What lies at its places when it is first opened is taken as right; nothing can know better.
- While a project is open and plays, a file that is replaced by computer is noticed at the next stop, or at the next opening.
- Opening a project reads its wavetable files completely, usually 1 to 2 MB each, up to six. Time on a Tracker: not measured.

## New before that, in `c269708b`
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
| DTC | 358,416 | 358,544 B (+128) | **1,904 B, the next limit** |
| OC RAM | 28,840 | 28,840 B | 3,928 B |
| External RAM, program part | 67,070,860 | 67,083,692 B (+12.5 KB) | 25 KB |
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
3. Automatic backups would need 16 of the 25 KB external RAM that are free, and card time during playback. I suggest measuring a backup during playback (step 5) first.

## The one hardware checklist
New and changed functions only. **First copy the whole card to a computer.** Steps 5 to 7 use copies or test projects, not your real work.

| | Do | Right when |
|---|---|---|
| 1 | Install, restart, play a busy project for 3 minutes | Config > Firmware shows 1.24.0; it sounds as before; no "sounds are missing" message |
| 2 | **Slice Auto** on the Amun Re break, then play it with Beat Slice | Every kick and snare has a marker |
| 3 | **Break Lab** on the same break: look at the colours. **Write Beat** three times on an empty track of 64 steps. **Layer** with a single kick, **Save New** | How many colours are wrong, of how many? Three different beats; the new instrument sounds like the preview |
| 4 | **Shift + Finetune** on a bass sample. CRAFTY library, **Search** "reese". Random Slices, Ratchets, **Revert**. The five new effects, once each | C plays a C; results in a few seconds; Revert brings it back; the effects finish |
| 5 | Make a folder `Projects/Test` and save two or three projects into it. Highlight `Test`, Shift + **Project Tools**, **Back Up All**, first stopped, then while a project plays. Once more after changing a few notes in one of them | Note both times and any dropout. The last time only that project has a new backup |
| 6 | In `Project Backups`, highlight `0001.txt` of the changed project, **Restore Backup**, open the new project | It is the state before the change |
| 7 | A test project with a CRAFTY wavetable, a CRAFTY preset **of your own** and a DX7 voice **of your own**: save, restart, play | The same sounds after the restart |
| 8 | The same project: on the computer rename its wavetable file. Open the project, save it. Rename the file back, open it again | First a message, and a plain sound. Then the right sound is back |
| 9 | **Collect All & Save**, then copy its folder in `Project Archives` to a **spare card**. There: **Restore Project**, open it | It sounds the same on the spare card |

The first backup of a project is a full copy of it, so Back Up All on everything needs that much free space. Do that after this test.

## Hardware results, Jamie, 1 Jan 2027, 13:25 (`2ab5e127` on his Tracker+)
**11 passed, 1 problem, 1 skipped.**

| Check | Result |
|---|---|
| 1, 2 Install, busy project | Pass |
| 3 Slice Auto | Pass: no hit missing, a few markers too many |
| 4 Drums, Write Beat | Pass: no wrong colours |
| 5 Layer | Pass (5 of 6 steps ticked) |
| 6 Tune, Search | Tuning passes. **Search fails: no text can be typed, the pads play the synth** |
| 7 Pattern Tools | Pass |
| 8 Five effects | Pass. Parallel Compressor: weak on a break. The effects first did not show: most likely they have to go into `System/Effects` after the move to the System folder, which our text did not say |
| 9, 10 Back up, go back | Pass, no dropout reported; times not given. Wish: names for backups (TG-180) |
| 11 Own sounds | Pass. No DX7 bank of his own, so that part is untested |
| 12 Missing wavetable | Pass. Wish: a warning that stays, name greyed (TG-181) |
| 13 Spare card | Skipped: restoring on another card is untested on hardware |

**TWP-091** (medium): the library's search opened the keyboard but left the pads with the synth's notes. The screen test put the text in directly, so it did not notice. Repair `fix/1.24.0-search-pads` `e1971780`: the pads type, Delete removes a letter, afterwards the pads play again. The test now types with the pads, fails on the old source and passes on the new one. Way round until then: arrow keys, then Enter. Merged into `feature/v1.25.0` and `feature/psyn-prototype`.

**Full suite on the repaired source `e1971780`, 1 Jan 2027: 58 of 58.** ITC and stack unchanged.
