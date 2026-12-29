# Milestone 2: files, effects and pattern additions

Not released and not yet tried on a Tracker.

## Save an instrument (CE-050)
Instrument Editor, **Effects** page, **Save .pti**. Stop playback first. Choose a folder and a name; the instrument is named after the file. An existing file is replaced only after a question, and only when the new one is complete.

## Effects that use a file or a text (CE-038 to 041, 043 to 046)
Copy the `.ptfx` files to `/Effects` on the card, as before. All your present effects keep working.

| Effect | What it does |
|---|---|
| Sample Cross-Mod | Mixes, ring-modulates or scrubs your sample with a second WAV file |
| Convolution Reverb | Puts your sample in a room; the room is a WAV file (impulse response) |
| Speech Gen | Speaks a text of up to 64 characters |

- On a parameter that says **Select...**, press its screen button and choose the file. The second file is cut at about 2.6 seconds mono or 1.3 seconds stereo.
- On **Edit...**, press the button and type with the pads. The keyboard has no full stop or comma.
- Your selection, undo and unsaved changes stay while you are in the file list.
- **More** on an effect's page leads to **Load Preset, Save Preset, Reset Params**. Presets go to `/Effects/Presets/<effect name>`. A preset stores where a second file is, not the file.

## Pattern
- **Volume lane OFF (CE-052):** turn the volume below 0 to get `!OFF`. It ends the step volume and goes back to the instrument's own. An active V effect on the same track still wins; use the effect's own `!OFF` for that. Volume, Random Volume and Roll sound as before. Older firmware ignores the command.
- **Note display (CE-053)** and **MIDI Program Change selects the pattern (CE-049)**: both in Config, both as before until you change them.
