# Multisample instruments (v1.27.0, in development)
Tested on the computer only. Up to 16 samples become one instrument: each key, and each loudness, plays the sample that fits.

**Instrument Parameters, hold Shift, press Tune.**

## The quick way
1. Load the samples into instruments **one after the other**, for instance 5 to 12. Names with a note map by themselves: `Piano C4`, `Bass_Eb2_soft`, `Choir 060`.
2. Choose the first one. **Shift + Tune** opens on **Auto Map**: press it.
3. Play the pads. In patterns use the **first** instrument for all notes.

- Without a note in the name, the Tracker listens to the sample (stop playback first). If it finds none, it says so: set **Root** by hand.
- Several samples of the same note become **velocity layers**, by words such as `pp`, `soft`, `mf`, `ff`, `v1`, `v2`, or in their order. The volume column chooses between them.
- `C4` in a file name is the Tracker's **C5**: the same pitch, other numbering.

## By hand
| Button | |
|---|---|
| Zone | which one you edit. Playing a pad shows the zone it uses |
| Sample | its instrument |
| Lowest, Highest | the keys it plays |
| Root | the key that plays it as recorded. Press it again and the Tracker listens to the sample |
| Softest, Loudest | the volumes it plays, 0 to 100 |
| **More:** Last, Auto Map | the last instrument to map |
| Add Zone, Remove | |
| Record | records a synthesiser (below) |
| Same Sound | all samples get the first one's envelopes, filter, volume and sends |
| Clear All | an ordinary instrument again. The samples stay |

The picture shows the keyboard from left to right and loudness from bottom to top. The bright block is the zone you edit.

## On the card (More, More)
| Button | |
|---|---|
| On Card | turn the jog to choose a saved multisample |
| Load | puts it into free instruments next to each other |
| Save | all its instruments and zones, in `Instruments/Multisamples/<name>` |
| Duplicate | a second one in the same project, to change without touching the first |

Stop playback first. The folder holds ordinary `.pti` instruments and one `zones` file: copy the whole folder to share it. Slices 49 to 64 are in a `.slices` file beside their instrument.

## Record a Synthesiser
For a Virus, Iridium, Peak, S1100 or anything else with MIDI and audio out. Stop playback and save the project first.

1. MIDI out to the synth, its audio to **Line In** (or USB). Choose the source and gain in the **Sample Recorder**.
2. **Record** on the zones screen. Set **Lowest**, **Highest**, **Every** (keys between samples), **Layers** (loudness steps) and the MIDI **Channel**.
3. **Try It** plays one note: check the level.
4. Second page: **Hold** (how long the key is down), **Tail** (the longest release), **Loops**, **Stereo**.
5. **Record.** The screen shows the memory and time it needs beforehand.

- Each take is trimmed, named, mapped and, with Loops on, looped. The release ends by itself when the synth is silent.
- **Stop** keeps what has been recorded so far.
- The takes are also in `Samples/Multisamples/Synth N`.
- The Tracker's own synths can't be recorded this way yet.

## Good to know
- **No extra memory:** the samples are ordinary instruments of the project. Each takes one of the 48 places.
- Envelope, filter and effects are each sample's own: change one, or use Same Sound.
- **Breaks and drums:** zones with one key each make a drum kit across instruments; loop points and play modes stay.
- Saved with the project, in archives and backups. **Older firmware** plays the first sample for all notes.
- Deleting one of the samples removes its zones.
