# Project Tools: check, collect, restore

File Manager: highlight a project's folder, hold **Shift**, press **Project Tools** (button 6). With nothing highlighted it is the open project, as it was last saved.

A project keeps all its samples in its own folder. What it does **not** keep: CRAFTY wavetable files, CRAFTY user banks and presets, and DX7 voices from your own banks. On another card those would be missing, or another sound would play.

| Button | |
|---|---|
| **Check Project** | Looks only. Says what is missing or damaged, and what it needs from this card. **Report** shows the details; they are also in `Project Reports` |
| **Check All Projects** | The same for everything in `Projects`, in one report |
| **Collect All & Save** | Puts the project and all it needs into `Project Archives`. The project itself isn't changed |
| **Back Up Project** | A numbered backup in `Project Backups`. Only what has changed is written, and every earlier backup stays |
| **Verify Archive** | Reads every byte of an archive and compares |
| **Restore Project** | Makes a project in `Projects` from an archive, and puts its sounds where this card needs them |
| **Relink Missing** | A wavetable file was moved? If there is one of the same name, it asks whether to use it |

## Take a project to another card
1. **Collect All & Save** on the old card.
2. Copy its folder from `Project Archives` by computer to `Project Archives` on the new card.
3. On the new card: highlight it, **Restore Project**. Then open it from `Projects`.

Nothing on the new card is replaced. If a name is taken, the new one gets a number.

## Backups
- **All projects at once:** highlight the folder `Projects`, then **Back Up** or **Collect All**. You don't have to open or save any project, and your sample library is not copied.
- **Go back to an earlier state:** in `Project Backups`, highlight the project's folder for the newest backup, or a numbered file inside it (`0003.txt`) for that one. **Restore Backup** makes a new project beside the old one.
- Don't delete single files inside a backup's `Files` folder: several backups may need them. To make room, delete a whole project folder there.

## Good to know
- An archive on the same card doesn't help if the card is lost. Copy it to a computer.
- Opening an archive directly works, but its CRAFTY and DX7 sounds may be wrong. **Restore** it first.
- From v1.24.0 a saved project also carries its own DX7 voices, CRAFTY banks and presets. If you change your banks later, it still sounds the same. "Project 1" in front of a DX7 name means: only this project has it.
