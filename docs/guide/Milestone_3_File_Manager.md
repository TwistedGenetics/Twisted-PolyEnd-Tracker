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
| 8 | Back | System Folder |

Left and Right change sides. Shift with the wheel or Up/Down selects a range. Copy, then Shift + Copy, pastes. Up to 256 items at a time.

**Every copy, move and delete asks first.** Cancel stops a running copy; what was not finished is removed.

**If a name is already there:** Keep both, Skip, Overwrite or Cancel. Overwrite is not offered for a project, or when moving a folder onto another. Copying a folder onto one with the same name adds to it; a project already in there stays, and the copy gets a number.

**Protected:** the project that is open, Workspace, System, Firmware.

**If the power goes during a copy, move, rename or delete:** switch on again with the same card. The Tracker tidies up before it opens your project. Don't delete `TWFILEOP.TMP` on a computer before that. **Deleting is permanent.**

## System folder

**Shift + System Folder** copies the Tracker's own folders (Effects, Envelopes, Fonts, Images, Snapshots, Themes, Patches) into **System**, where Polyend's CE 1.1.1 keeps them. It looks first and tells you how many files and how much space; nothing happens until you press Yes.

- The old folders stay on the card, unchanged. Older firmware goes on using them.
- If a file in System has the same name but other contents, yours gets the name and the other one a number (`_1`).
- Cancel, a power cut or a full card: the old folders stay in use. Start it again and it goes on.
- **Back:** the same button now says Old Folders. It copies what you made since then back, and the Tracker uses the old folders again.
- /Crafty, /DX7, your samples and your projects are not moved.

Not there yet: a viewer for pictures and texts.
