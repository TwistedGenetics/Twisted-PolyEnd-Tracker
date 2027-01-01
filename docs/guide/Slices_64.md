# Up to 64 slices (in development, after v1.25.0)
Tested on the computer only.

- **Break Lab:** Hits and **64 parts** now give up to 64 slices. **Shift + Left / Right** moves 16 slices at once.
- **Sample Playback:** Slice Auto, Slice Equally and adding by hand go up to 64.
- **Pads:** there are 48. Choose a slice behind 48 and the pads play the last 48 slices; choose one of the first again and they go back.
- **Patterns:** slice 49 is the note above slice 48, and so on. The slice effect reaches all 64.
- **Projects, copies, backups and archives** keep all of them.
- **Older firmware** (and Polyend's) opens the project and plays the first 48; notes above play slice 48. A message tells you when an instrument gets more than 48. If you change its slices there, the others are left out here, and a message says so.
- **Exported .pti:** a small file with the same name and `.slices` lies beside it. Copy both.
- **If something goes wrong:** the Tracker says which instrument has only 48 slices and why: the file with the others is missing, damaged, was changed elsewhere, or can't be read. It is never left out silently.
- **Full or faulty card:** "Slices 49 to 64 not saved". Nothing on the card is replaced, and all of them stay in memory: make room and save again.
- **Check Project** (File Manager) finds a missing or damaged file as well. Full backups and ZIP archives contain it.
- **Saving a project:** if an instrument's slices 49 to 64 can't be read, the project is not saved, and the message names the instrument; what was saved before stays whole. If they are lost for good, **save again** to save without them. If the saved project still has them, they come back by themselves.
- **Another sample in the same place** never gets the old one's slices, even if its first 48 are the same.
