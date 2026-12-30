# Milestone 7: external RAM and subfolders (30 Dec 2026)
Built and tested on the computer, not on a Tracker. No GitHub build.

## External RAM: 40 KB recovered
`feature/memory-recovery` `045ede0b`, on top of the new display (`feature/display-full`).

| Tracker+ | Free external RAM |
|---|---|
| Before CE-001 | 15,756 B |
| With the new display | 3,148 B |
| **With this change** | **44,092 B** |
| With subfolders as well | 38,204 B |

- Work that starts and ends inside one call of the main loop now shares one block of 48 KB (`OneCallBuffer.h`) instead of having 88 KB of its own: the CRAFTY wavetable reader, Capture's evaluation, the zoomed waveform, the theme file. None of them calls another or runs in an interrupt. Capture's record of what you play keeps its own memory.
- Sample memory, sound, projects, ITC (+0), DTC (+0) and stack (7,272 B) are unchanged.
- Left alone on purpose: the slice detector's 8 KB (it reads values left over from its last step, sharing would change slices at the end of a sample); the song and pattern copies, 32 KB (project data: a mistake there costs songs); Chorus and Flanger, 16 KB each (could share; needs a look at switching effects).

## CE-029, first part: subfolders for effects, themes and fonts
`feature/subfolders` `a2dbbfec`, on top of the above.
- `.ptfx` effects, themes and fonts are also found one folder deeper. Files outside subfolders keep their place in the lists, so a saved theme or font choice stays right.
- Saved effect presets go by the file's name, so they still find an effect that was moved to a subfolder.
- A name or path that is too long is left out. Before, it could be cut, and the effect then failed to load.
- Left for CE-029: patch lists of the stock synths (listed by the synth library), DX7 banks, CRAFTY's own wavetable folder. Samples, projects and CRAFTY wavetable files had subfolders already.

## Tests
`feature/memory-recovery`: 44 of 44. `feature/subfolders`: 45 of 45, one of them new (the limits, order, stopping and too long names on a made-up card). Both with GitHub's compiler version; start-up audit passed; no new call from ITC into flash; stack 7,272 B.
