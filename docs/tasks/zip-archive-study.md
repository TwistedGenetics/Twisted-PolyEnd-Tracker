# ZIP archives: study (TG-176), 1 Jan 2027

**Result: practical, without more memory. Recommended as an export beside the folder archive, not instead of it.**

| Question | Finding |
|---|---|
| Memory | A ZIP with stored (uncompressed) files is written front to back. Needed: the copy buffer we have, and 46 bytes plus the path for each file at the end. That list can be read back from `archive.txt`, so it needs no memory of its own |
| Checksums | ZIP uses CRC-32, which our manifest already has for every file |
| Compression | Left out. WAV files shrink little, and a compressor needs 32 KB or more and much time |
| Size | 4 GB and 65,535 files without the ZIP64 extension, which is also FAT32's limit for a file. Larger projects stay folders |
| Speed | The same as Collect All: every byte is read and written once |
| Power cut, full card | One unfinished file under a temporary name, renamed at the end. Simpler than a folder |
| Reading | Our own stored ZIPs: simple. ZIPs made on a computer are mostly compressed: unpacking needs a 32 KB window, which the work buffer has. Paths must be checked (`..`, absolute, too long) before anything is written |
| Names | UTF-8 flag set; the Tracker's names are plain ASCII |

**Proposed order:** 1. "Collect as ZIP" from a finished archive folder. 2. Restore from a ZIP that the Tracker made. 3. Restore from any ZIP. Steps 1 and 2 fit one milestone. Nothing has been written yet.
