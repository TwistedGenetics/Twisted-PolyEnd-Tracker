# TG-111: a clearer CRAFTY wavetable browser (proposal, 24 Dec 2026)

**Planning only. Nothing is implemented, built or approved.** Read from the source at `fc60c05`; items marked *host* were run on a computer with a simulated card.

## Why it is hard to use today

| Finding | Evidence |
|---|---|
| The file name is often not visible | A value cell holds 23 characters (`kMaxSynthListStringLen` 24) and is filled from the start of `folder/file`, so the folder uses the space |
| No position or total | The list knows both (`sortPos`, `sortedCount`), the screen shows neither |
| A failed load is silent | `serviceFileTables` drops the result of `readTableWaves`: the bank's own wave plays, the file's name stays on screen, and it is not tried again until the choice changes |
| A folder with sub-folders is split in two | Sorted by whole path, `Basses/Virus/x.wav` lands between `Basses/Alpha.wav` and `Basses/Zeta.wav`; Shift+jog visits `Basses` twice (*host*) |
| Files can look missing during a re-scan | See TWP-078 below (*host*) |

## Proposed screen (Oscillators page)

| Row | Example | Jog |
|---|---|---|
| Table 1 Folder | `Virus TI2` | Changes folder and picks its first file. The first choice is `Off (Bank)` |
| Table 1 File | `Growl 07` | Moves through this folder only, stopping at each end. Shift: 10 at a time |
| Table 1 Status | `12/128 Loaded` | Read only |

The same three rows for Table 2: 12 rows in all, and the page shows 14. It uses the existing list font, which gets no smaller.

- **Names:** no `.wav` and no folder in the File row. A name over 23 characters keeps its start and end (`Very Long Na~ Take 02`), because numbered files differ at the end. Files directly
  in `/Crafty/Wavetables` show folder `(Main)`. A sub-folder shows its last part first: `Virus < Basses`.
- **Status:** `Scanning`, `Loading`, `Loaded`, `Missing`, `Not a WAV`, `Bad format`, `Read error`, `Silent file`, `No voice`. On an error the bank's wave keeps playing, as now, but the screen says so.

## Compatibility

- **No new patch parameters.** Folder and Status are screen rows only. The patch still stores one number for each table, from `/Crafty/TableIndex.txt`.
- Numbers, the index file, projects, patches and bank version 2 do not change. Older firmware reads everything as before.
- Sound does not change: the loader's conversion, the 150 ms rest before loading and the fall-back to the bank stay.

## Large folders and long names

| Limit today | Value | What happens beyond it | Proposal |
|---|---|---|---|
| Files, missing ones included (numbers are never reused) | 4,000 | Extra files are silently left out | Say `Library full` |
| Room for all paths | 200 KB (51 characters each at 4,000 files) | The same | The same |
| Folders / their names | 512 / 32 KB | Folder silently skipped | Say so |
| Path length on the card | 299 characters | Cut, so the file cannot be opened | Skip and report |
| Path in a saved Library preset | 167 characters | Save As already warns | No change |
| Reading a folder | One whole folder in one main-loop pass, no limit | A big folder makes one long pass (adds to TWP-077) | Read at most 32 entries a pass |

The time to read a large folder on the Tracker has **not been measured**. The slice size should be set from a hardware figure.

## Cost

- **Audio interrupt:** nothing added. All the work is in the main loop, and no ITC code changes.
- **Sample memory and heap:** no change. The folder list can reuse the scan's own 34 KB, unused between scans, if a re-scan keeps the old list until the new one is ready. Status needs under 100 bytes. External RAM free: 28,148 B production, 15,316 B diagnostic.
- **Flash:** a few KB (estimate, not measured).

## TWP-078: found while reading (exists in v1.20.1 too)

A re-scan starts when a new CRAFTY voice is made, at most every 20 s. It first marks every file as absent, then finds them again one folder a pass. Until a file's folder has been read (*host*):
- the row says `Missing:`, and one jog step goes to `Off` or to the first file, not to the neighbour;
- a file due to load in that time counts as missing, so the bank's wave plays until the table is chosen again (from the code, not reproduced).

Finding a preset's files and saving them do not use this mark, so saved references are safe. How often it happens on the Tracker is unknown: it depends on the number of folders. Fix: keep the old marks until the scan ends.
It can be fixed alone, before TG-111, if ChatGPT wants it.

## Suggested stages, each needing approval

1. TWP-078, and an end to silent load failures (`Status`).
2. Folder and File rows, names, position and total, sub-folder order.
3. Folder reading in slices, and messages at the limits.

**Tests:** host tests for order, stepping, a re-scan in use, limits, and every status, including broken WAVs; old projects and banks load the same; the label test (`test_ui_text.py`). On the Tracker: one check with Jamie's own folders, with no renaming or removing of files.

## Decisions for Jamie

1. At the end of a folder: stop (recommended), or run on into the next as now?
2. Is Shift = 10 files at a time right, now that folders have their own row?
3. Three rows for each table, or two with the position in the File row (which leaves fewer letters for the name)?
