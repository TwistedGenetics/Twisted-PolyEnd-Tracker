# Project Tools: check, collect, restore

File Manager: highlight a project's folder, hold **Shift**, press **Project Tools** (button 6). With nothing highlighted it is the open project, as it was last saved.

A project keeps all its samples in its own folder. What it does **not** keep: CRAFTY wavetable files, CRAFTY user banks and presets, and DX7 voices from your own banks. On another card those would be missing, or another sound would play.

| Button | |
|---|---|
| **Check Project** | Looks only. Says what is missing or damaged, and what it needs from this card. **Report** shows the details; they are also in `Project Reports` |
| **Check All Projects** | The same for everything in `Projects`, in one report |
| **Collect All & Save** | Puts the project and all it needs into `Project Archives`. The project itself isn't changed |
| **Back Up Project** | A copy for this card, in `Project Backups` |
| **Verify Archive** | Reads every byte of an archive and compares |
| **Restore Project** | Makes a project in `Projects` from an archive, and puts its sounds where this card needs them |
| **Relink Missing** | A wavetable file was moved? If there is one of the same name, it asks whether to use it |

## Take a project to another card
1. **Collect All & Save** on the old card.
2. Copy its folder from `Project Archives` by computer to `Project Archives` on the new card.
3. On the new card: highlight it, **Restore Project**. Then open it from `Projects`.

Nothing on the new card is replaced. If a name is taken, the new one gets a number.

## Good to know
- An archive on the same card doesn't help if the card is lost. Copy it to a computer.
- Opening an archive directly works, but its CRAFTY and DX7 sounds may be wrong. **Restore** it first.
- Stop playback while you restore.
- Don't delete `/DX7/~Restored`: restored projects play from it.
