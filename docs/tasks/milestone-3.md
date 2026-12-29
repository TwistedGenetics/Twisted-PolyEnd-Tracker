# Milestone 3: file manager (started 29 Dec 2026)

Branch `feature/milestone-3` `5944d255`, on `feature/milestone-2`. **Only the copy engine is built; there is no screen yet.**

| ID | State |
|---|---|
| CE-026, 028 | Copy, move, delete of files and folders, progress and cancel: engine from CE 1.1.1, 11 tests pass |
| CE-027, 030 | The name inside a project or `.pti` follows its file name: ported, not yet used by a screen |
| CE-025 | Two-pane screen: next |

Changed against Polyend's engine:
- A copy gets its real name only when every byte is there. Polyend's deletes the old file first
- A short read or an unreadable folder is an error; Polyend's counts it as copied
- A replaced file or folder steps aside during a move and comes back if the move fails
- Nothing can be put into the Workspace (the open project)

Limit: if the power goes in the instant between deleting the old file and renaming the new one, the complete new file is left as `~copying.part`.

The full mandatory suite has not been run on this branch yet; it is run before review of the finished feature.
