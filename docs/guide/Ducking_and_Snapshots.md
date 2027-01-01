# Ducking and mixer snapshots

Both are in **Master** (page 1/3): hold **Shift**, and the Limiter and EQ buttons become **Ducking** and **Snapshots**.

## Ducking: the bass gets out of the kick's way

Each note on one track turns other tracks and synths down for a moment.

1. **Ducked By**: the kick's track. Off switches ducking off.
2. **Part**: turn to the bass, for instance Synth 1 or Track 3. **Ducks**: press for Yes. Do this for each part. The three synths are on to begin with.
3. Press Play and turn **Amount** (how far down) and **Return** (how long until it is back).

| Button | What it does |
|---|---|
| Ducked By | Off, or the track whose notes trigger it |
| Notes Of | Any, or only the notes of one instrument on that track: the kick and not the snare |
| Amount | 0 to 100 %. 100 % is silence |
| Hold | how long it stays down, before it returns |
| Return | how long it takes to come back |
| Part, Ducks | each track and each synth on its own |

Starting points:

- **Jungle, drum and bass (170 BPM):** Amount 60, Hold 10 ms, Return 90 ms. Short, so that fast kicks leave room for the sub.
- **UK garage, speed garage (130 BPM):** Amount 70, Hold 20 ms, Return 180 ms.
- **Pumping pads:** Amount 90, Return 400 ms.

Good to know:

- A muted track triggers nothing. For a silent trigger, put MIDI notes on a track and choose that track.
- It follows the notes, not the sound. A break that plays as one long sample triggers once; cut into slices, it triggers with each slice.
- Delay and reverb tails are not ducked, and neither are separate stems of an export. The song export is, exactly as you hear it.

## Snapshots: eight mixers in one project

A snapshot holds the levels and mutes of the eight tracks, delay, reverb, dry mix and line in, and the levels of the three synths.

1. **Snapshot**: choose 1 to 8. **Store** keeps the mixer as it is now. A used one asks for a second press.
2. **Recall**, or **pads 1 to 8**, brings one back.
3. **When**: Now, Next Bar, or Pattern (at the end of the pattern). Tracks come back in time for the note on the first step.
4. **Fade**: Off, or 1 to 64 steps.

5. **Brings**: **Mixer**, **Macros** (the six macros of each of the three synths and nothing else), or **All**. Each snapshot always stores both, so you can change this later. Fade moves the macros too.

**Tip:** two snapshots of one CRAFTY sound, closed and open, **Brings** Macros, **When** Pattern, **Fade** 16 steps: a filter build-up on one pad.

## Scenes in the Performance screen

A scene holds which value each of the 12 effects has, and which tracks they are on for.

1. Set up the effects with the pads and the track buttons.
2. Press **Rec** (editing), then **Shift + pad 1 to 8**: "Scene 1 stored". Press Rec again to leave editing.
3. **Shift + pad 1 to 8** brings the scene back, all at once. What it does not use is switched off.

- A scene stores the chosen row of each column, not the number in it: change the number while editing and every scene that uses it follows.
- Keep one scene with everything off: one press ends all effects.

All of this is saved with the project, in `patterns/twistedMixer`. Older firmware ignores that file, and leaves it out when it saves the project under a new name.
