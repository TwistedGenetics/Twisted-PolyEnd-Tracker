# Project Archive & Recovery (1 Jan 2027)
**State: works in the computer tests, for ChatGPT's review. Nothing here has run on a Tracker.** In the v1.24.0 candidate, `release/1.24.0` `2ab5e127` (docs/tasks/release-1.24.0.md). `feature/project-archive` `a445dde5` is the first part only. Specification: docs/specs/PROJECT_ARCHIVE_AND_RECOVERY.md

## What a project needs from the card
| | Where it is | In danger on another card |
|---|---|---|
| Audio of every instrument, streamed ones too | Inside the project's own folder | No. **A project does not need the sample library** |
| Impulse responses, effects, grooves | Already in the audio or the patterns | No |
| CRAFTY wavetable files | `/Crafty/Wavetables`; the project keeps only a number, and numbers differ per card | **Yes** |
| CRAFTY user banks and presets | By place in the user file, or by place among the main folder's WAVs | **Yes** |
| DX7 voices from your own banks | By place among the files of `/DX7` | **Yes** |

**Fault found, in all versions with these synths:** a new bank in `/DX7`, or a WAV in the main wavetable folder, can move the places. Older projects then play another sound, without a message. **Cured by TG-177, next section.**

## TG-177: a project knows its sounds by their content
Saving a project also writes a small file, `patterns/twistedSounds`, into its folder: the DX7 voices, CRAFTY user banks and presets it uses, whole, and path, size and checksum of its wavetable files. Older firmware ignores it. Opening the project compares it with the card:

| The sound | Result |
|---|---|
| Is where it was | As always |
| Has moved on the card | The project uses its new place |
| Is not on the card, or was changed there | The project plays its own copy, from memory. The card's banks aren't touched. DX7 shows it as "Project 1 NAME" |
| Has no room (3 DX7 voices, free CRAFTY places), or a wavetable is missing or **has other content** | A plain sound of the factory's, and the message "N of the project's sounds are missing". **The original stays in the record** and is back as soon as the card has it |
| The record itself is damaged | Its second copy (`twistedSounds.bak`). If both are damaged: a message, and nothing is written over them (Relink Missing makes a new one, if the player says Yes) |

A project that was never saved with this version has no such file: it plays by place, as before, until it is saved once. Nothing has to be resaved: **Collect All and the backups make the record themselves.** They can only record what is at the old place at that moment, so make them before you change your banks.

**TWP-090, found here, in v1.23.1 and older too:** a DX7 voice from your own banks could come up as the plain default voice after a start, because the card's list was read after the project. Shown with the old code in a test, corrected, tested. Not seen on a Tracker.

## Backups (TG-168, 169, 173, 174; TG-172 partly)
`Project Backups/<project>` holds `0001.txt`, `0002.txt` ... and one folder `Files`, where each file is stored **once**, however many backups use it. A new backup writes only what is new or changed. Nothing changed: no new backup, and it says so. Each list has sizes and checksums, and contains the sounds from the card too, so a backup also restores on another card.

- **Back Up All** and **Collect All** on a folder in `Projects` (or `Projects` itself) do every project below it, with one report. Projects that haven't changed are only read.
- **Restore Backup:** highlight the backup folder (the newest) or one numbered list (that one). It makes a new project beside the old one.
- If a folder of that name in `Project Backups` is itself a project (a copy made by hand), it is left alone and the backup goes into `<name>~`.
- Nothing is ever deleted automatically.
- Power cuts: 65 positions during a backup, FAT32 and exFAT. The earlier backups stay whole and the next one works. Full card: refused, earlier backups whole. **One fault found on the way and repaired:** a cut during a rename could leave two names for the same data, and the next backup then damaged it.

## Use
File Manager: highlight a project's folder (or nothing: the open project), **Shift + Project Tools** (button 6, before: Back Up Project).

| Button | ID | |
|---|---|---|
| Check Project | TG-157, 159 | Reads only. Result on the screen, details in `Project Reports/<name>.txt` |
| Check All Projects | TG-158 | Every project below `Projects`, one report. The size of the sample library doesn't matter: it is never walked |
| Collect All & Save, or All Projects | TG-160, 161, 174 | Shows files, size and what is missing, then asks. Makes `Project Archives/<Name>`, `_1`, `_2` ... |
| Back Up Project, or All Projects | TG-169, 174 | See Backups |
| Verify Archive, or Backup | TG-163 | Every byte against the list |
| Restore Project, or Backup | TG-162, 173 | Checks all, asks, then makes `Projects/<Name>`, numbered if the name is taken |
| Relink Missing | TG-164 | Wavetables only: one file of the same name elsewhere is offered, each with a question. Several: they are in the report |

## The archive
A folder that any firmware opens as a project, plus `Assets` and `archive.txt`: format number, project, firmware, synths, needs, then CRC-32, size and path of each file, and a checksum of the list. Each file is read back and compared after writing. Restore never overwrites:
- What is on the card already is found by its content and used, wherever it is.
- Wavetables go to their old path; under a number if another file is there; into `Restored` if they came from the main folder, so that no user bank moves.
- CRAFTY banks, presets and DX7 voices that this card doesn't have stay in the project and play from there. **Restore writes nothing into `/DX7` or CRAFTY's user file any more.**
- The project's patches get the numbers of this card. Nothing else in it changes.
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
- A project that keeps a sound of its own holds it until another project is opened. To have it in the card's banks, save it there by hand.
- A conflict restored twice puts a second numbered copy of the wavetable on the card.
- **Automatic backups (TG-170, 171) are not built.** They need about 16 KB of the 25 KB of external RAM that are free, and card time while you play; that has to be measured on the Tracker first. Old backups have to be deleted by hand, as whole project folders
- Plugins (TG-166, 167) are not in it: the plugin host is on its own branch.

## Memory and stack
| | v1.23.1 | v1.24.0 with all of this |
|---|---|---|
| ITC | 129,792 B | 129,792 B |
| DTC | 358,416 | 358,536 B, 1,912 B free |
| External RAM | 67,070,860 | 67,083,452 B, 25 KB free |
| Sample memory | | unchanged |

The job itself lies in the File Manager's shared work memory. **Stack:** the tool now also measures the File Manager. Copying or backing up a project needed up to 9,400 B, in v1.23.0 as well: over our 6 KB rule, but the Tracker+ has 20 KB, so it is no danger. Now 7,064 B; the new code 5,360 B. The card library adds up to 2 KB.

## Next
TG-170 and 171 (on save, timed), the rest of 172 (storage, keeping the last N), 175 (label for backups on the same card), 176 (ZIP study); 166 and 167 on the plugin branch.

## On the Tracker
In the one checklist of docs/tasks/release-1.24.0.md.
