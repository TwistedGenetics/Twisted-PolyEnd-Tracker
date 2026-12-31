# Project Archive & Recovery: first part (31 Dec 2026)
**State: works in the computer tests, for ChatGPT's review. Nothing here has run on a Tracker.** Branch `feature/project-archive`, on top of v1.24.0's source, with the v1.23.1 repair. Suite 58 of 58. Specification: docs/specs/PROJECT_ARCHIVE_AND_RECOVERY.md

## What a project needs from the card
| | Where it is | In danger on another card |
|---|---|---|
| Audio of every instrument, streamed ones too | Inside the project's own folder | No. **A project does not need the sample library** |
| Impulse responses, effects, grooves | Already in the audio or the patterns | No |
| CRAFTY wavetable files | `/Crafty/Wavetables`; the project keeps only a number, and numbers differ per card | **Yes** |
| CRAFTY user banks and presets | By place in the user file, or by place among the main folder's WAVs | **Yes** |
| DX7 voices from your own banks | By place among the files of `/DX7` | **Yes** |

**Fault found, in all versions with these synths:** a new bank in `/DX7`, or a WAV in the main wavetable folder, can move the places. Older projects then play another sound, without a message. Restore works around it; the cure is TG-177.

## Use
File Manager: highlight a project's folder (or nothing: the open project), **Shift + Project Tools** (button 6, before: Back Up Project).

| Button | ID | |
|---|---|---|
| Check Project | TG-157, 159 | Reads only. Result on the screen, details in `Project Reports/<name>.txt` |
| Check All Projects | TG-158 | Every project below `Projects`, one report. The size of the sample library doesn't matter: it is never walked |
| Collect All & Save | TG-160, 161 | Shows files, size and what is missing, then asks. Makes `Project Archives/<Name>`, `_1`, `_2` ... |
| Back Up Project | TG-005 | As before, now also for a highlighted project |
| Verify Archive | TG-163 | Every byte against the list |
| Restore Project | TG-162 | Checks all, asks, then makes `Projects/<Name>`, numbered if the name is taken |
| Relink Missing | TG-164 | Wavetables only: one file of the same name elsewhere is offered, each with a question. Several: they are in the report |

## The archive
A folder that any firmware opens as a project, plus `Assets` and `archive.txt`: format number, project, firmware, synths, needs, then CRC-32, size and path of each file, and a checksum of the list. Each file is read back and compared after writing. Restore never overwrites:
- What is on the card already is found by its content and used, wherever it is.
- Wavetables go to their old path; under a number if another file is there; into `Restored` if they came from the main folder, so that no user bank moves.
- CRAFTY banks and presets get free places from the top of the user file. DX7 voices go into `/DX7/~Restored`, last in the list.
- The project's patches get the new numbers. Nothing else in it changes.
- What was missing already stays missing, by name: it never plays another file instead.
- A synth this firmware doesn't have is reported; its patch is kept.

A new engine or plugin needs one entry in `ProjectEngines.cpp` (TG-165).

## Tests: `tools/archive/run_archive_tests.py`, in the mandatory suite
The Tracker's own card library, FAT32 and exFAT, and the real CRAFTY and DX7 engines; each start in a process of its own.

| | Result |
|---|---|
| **Clean card** (TG-178): collected, carried over, restored | CRAFTY and DX7 parts give the **same samples, bit for bit** |
| Card with other files in the same places and numbers | The same; that card's own project sounds as before |
| Same card; restored twice | Nothing added twice |
| Every file of an archive damaged, cut or missing | Refused; nothing on the card changed |
| List with a path outside, or of a newer format | Refused |
| Power cuts during collect, restore and relink, about 180 in the usual run | Whole or absent; the next try succeeds and sounds the same |
| Cancel at 30 places, full card, old project formats, 300 small files | Pass |
| Three faults put in on purpose | Noticed |

## Limits, stated plainly
- **Damage inside a project's own files is only partly visible to Check:** on the Tracker+ their built-in checksums are always 0. It finds missing, cut and unreadable files, not a changed byte in audio. An archive has real checksums: a damaged archive is always noticed.
- What is not saved yet is not in an archive. The screen says so.
- An archive on the same card is no protection against losing the card.
- Up to 24 needs per project (3 parts have at most 5 each).
- DX7 holds 8 banks. If all are taken, a restored voice doesn't get in. Restore says how many sounds are not here, but that part then plays whatever voice has its old number, until you choose one.
- A conflict restored twice puts a second numbered copy of the wavetable on the card.
- During a restore CRAFTY's user file (144 KB) is written in one go. Screen and card stand still for that time; how long is **not measured**. Best with playback stopped.
- Plugins (TG-166, 167) are not in it: the plugin host is on its own branch.

## Memory and stack
| | v1.24.0 `8863259d` | This branch |
|---|---|---|
| ITC | 129,792 B | 129,792 B |
| DTC | 358,440 | 358,488 B (+48, of which 32 for Safe Boot), 1,960 B free |
| External RAM | 67,086,484 | 67,088,916 B (+2.4 KB), about 20 KB free |
| Sample memory | | unchanged |

The job itself lies in the File Manager's shared work memory. **Stack:** the tool now also measures the File Manager. Copying or backing up a project needed up to 9,400 B, in v1.23.0 as well: over our 6 KB rule, but the Tracker+ has 20 KB, so it is no danger. Now 7,064 B; the new code 5,360 B. The card library adds up to 2 KB.

## Next
TG-168 to 173 (what changed, incremental and automatic backups, history), TG-174 batch, TG-177, TG-176 ZIP study; TG-166, 167 on the plugin branch.

## On the Tracker, later: 6 steps
1. **Check Project** on a project with a CRAFTY wavetable and a DX7 voice of your own. The report names both.
2. **Check All Projects**. Note how long it takes.
3. **Collect All & Save**, playback running. Listen for dropouts.
4. **Verify Archive**.
5. Copy the archive to an empty card by computer, into `Project Archives`. **Restore**, open it, compare the sound.
6. **Cancel** once in the middle of Collect. No half archive stays.
