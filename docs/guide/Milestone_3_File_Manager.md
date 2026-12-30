# File Manager (test version, not on a Tracker yet)

**File > File Manager** (button 8). Two lists side by side: what you copy or move goes from the active side to the other.

| Button | Does | With Shift |
|---|---|---|
| 1 | Enter a folder, or select a file | Select (folders too) |
| 2 | New folder | Select all / clear |
| 3 | Preview a WAV (hold) | Preview volume |
| 4 | Copy to the other side | Other side goes to this folder |
| 5 | Move to the other side | Info |
| 6 | Delete | Clear selection |
| 7 | Rename | Swap sides |
| 8 | Back | Back |

Left and Right change sides. Shift with the wheel or Up/Down selects a range. Copy, then Shift + Copy, pastes. Up to 256 items at a time.

**Every copy, move and delete asks first.** Cancel stops a running copy; what was not finished is removed.

**If a name is already there:** Keep both, Skip, Overwrite or Cancel. Overwrite is not offered for a project, or when moving a folder onto another. Copying a folder onto one with the same name adds to it; a project already in there stays, and the copy gets a number.

**Protected:** the project that is open, Workspace, System, Firmware.

**If the power goes during a copy, move, rename or delete:** switch on again with the same card. The Tracker tidies up before it opens your project. Don't delete `TWFILEOP.TMP` on a computer before that. **Deleting is permanent.**

Not there yet: a viewer for pictures and texts, and Polyend's new System folder.
