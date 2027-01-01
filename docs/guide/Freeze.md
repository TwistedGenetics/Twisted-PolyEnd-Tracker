# Freeze and Bounce (v1.26.0, in development)
Tested on the computer only. **Pattern screen, Rec on, select the notes, More, Render Selection.**

## Freeze: a synth part becomes one sample
1. Select the synth's notes, for instance track 3, all steps. Include one of tracks 1 to 8; otherwise the Tracker takes an empty one.
2. **Render Selection**, then **Freeze**. The name is filled in already.
3. The Tracker renders the notes with their ending, loads the sample into a free instrument and puts one note in their place, as loud as before.

Now the synth is free for another sound, and the part costs hardly any processor time.

- **Unfreeze:** select the frozen note, Render Selection, **Unfreeze**. All notes come back, also after saving and restarting. Undo does it too, straight away.
- **The synth's sound** is saved as a patch with the sample's name. Load it before you unfreeze if the synth plays something else by now.
- **The master is not in it** (limiter, saturation, bass, reverb and delay), so nothing is applied twice. If only one synth is frozen, its reverb and delay amounts go over to the sample.
- MIDI notes, tempo, swing and controller effects stay in the pattern.

Good to know:
- It plays at the tempo it was rendered at.
- Notes that began before the selection are not in it. The ending is cut when the pattern comes round and the sample starts again.
- Chance and Random are frozen as they fell this time.
- Ducking goes by track: if the synth was ducked, switch on Ducks for the sample's track.
- Reverb and delay **effects** in the pattern are not in the sample.

## Bounce without the master
**Sound: No Master** on the same screen does it for Render, Render & Load and Render & Slice. **As Heard** is as it was before.

**Jungle:** bounce a break with its slices and effects, No Master, Render & Slice: your own chopped break, ready to chop again.

# Master EQ in exports
What you hear of the Master EQ is made by the audio chip, so it was never in an exported file. **Master, EQ, In Exports: On** puts it into Song, Pattern and the master stem. It is off to begin with, and is kept with the project. The curves are close to the chip's, not identical. Strong boosts can clip: lower the Limiter's or the tracks' level first.
