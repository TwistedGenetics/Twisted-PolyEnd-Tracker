# Milestone 4: sequencer and song sections (30 Dec 2026)

For ChatGPT's review. Branch `feature/milestone-4` `2dc59f37`, on `feature/milestone-3` `80ecf07f`. **Local builds only: no GitHub run, no package, not tried on a Tracker, not merged.**
Use: `docs/guide/Milestone_4_Sequencer.md` on that branch.

## In it
| ID | What |
|---|---|
| TG-071, 072 | Rotate by steps; shift in 1/48 of a step. No note is lost |
| TG-075 | Humanise: timing and volume, 0 to 100 % |
| TG-076, 077 | Pattern Mutate: intensity, other takes, locks for notes, rhythm, volume, effects. Heard while turning; Revert, Keep, Undo |
| TG-080 | Rolls that speed up or slow down |
| TG-069, 070 | Length per track, polymeter |
| TG-093, 094 | Copy and move whole song sections, also while the song plays. Names and loops (TG-089 to 091) are in since v1.20 |
| TG-012, 016, 017, 019 | Break Lab's slice places, gain, reverse, lock and settings are kept with the project |

## How the existing music is protected
- **A track length counts only in a pattern with a mark** in four bytes that every firmware so far writes as 0. Without the mark the sequencer takes the same path as before.
- 3,000 random projects (songs, loops, selections, Performance mode, swing, chance, rolls, micro-moves, MIDI) were played by the sequencer of `80ecf07f` and by the new one on a computer: 3.0 million notes, 0 differences, MIDI clocks included.
- The tools change a pattern only from the main loop, and each has one undo step. They use no memory of their own.
- Older firmware plays all tracks at track 1's length. The Tracker warns on Keep. If older firmware saved over the lengths, it says so when the pattern is opened; the notes are untouched.
- Break Lab's settings are a separate file. Damaged or half written: as if there were none.

## Found on the way
- Performance mode, backwards, on tracks 9 to 16: after a change of the pattern length these tracks could begin outside the pattern. Corrected.
- Capture used the same out-of-date lengths on tracks 9 to 16. Corrected.
- Shortening a pattern changed the length bytes of tracks 1 to 8 only. Now all.

## Checks (all on a computer)
| Check | Result |
|---|---|
| Mandatory tests | 40 of 40; 3 of them new. ARM comparison of the sound engines: 0 differences |
| Sequencer against Milestone 3 | 3,000 random projects, 3.0 million notes, 0 differences |
| Tools, lengths, sections | Heard through the real sequencer: timing to 1/48 of a step, swing, pattern ends, song changes, break command, start in the middle, Performance mode; 4,000 random songs for sections |
| Pattern Tools screen | 75,000 random presses with the real Undo, while playing; Revert and Keep exact |
| Break Lab's settings | Restart, changed markers, 400 damaged files, card errors |
| Start-up audit (IR-013), stack | Pass; 7,272 B chain unchanged |

| Memory | Milestone 3 | Milestone 4 |
|---|---|---|
| Fast RAM (ITC), of 131,064 B | 128,392 | 128,648; no new calls into flash |
| Internal RAM (DTC), of 360,448 B | 357,636 | 357,764 |
| Sample memory and external RAM | | Unchanged |
| Flash | 15.14 % | 15.23 % |
| Original Tracker, flash | 99.69 % | 99.95 % |

The Mini builds too: ITC 128,640 B, DTC 358,028 B.

## Limits
- A track can't be longer than track 1. A looped selection ignores track lengths.
- The .it export writes a shorter track out as often as it is heard in one turn of the pattern.
- **The original Tracker's flash is full: 524 bytes left.** It plays track lengths but has no Pattern Tools, no section copy or move, and doesn't keep Break Lab's settings. Later features can only go there if something is taken out.
- Not measured: anything on a Tracker, CPU load and deadlines. The new code adds a division per track and step only in patterns with track lengths.

## CE-003, one voice for mono samples: assessed, not taken over as it is
Today a mono sample is worked out twice, left and right, with the same result. Polyend's 1.1 works it out once and copies it. That could save a good part of the sample voices' time. Read in the source, not measured:

| Effect of Polyend's version | Consequence |
|---|---|
| When a mono note follows a stereo one, the right side is cut and jumps to the left side's tail | A click is possible |
| Reverb and delay sends take one side at full level instead of two at half | The last bit can differ |
| Our stereo correction (D6) works on the same lines | Conflict |

**Solution, next to be built:** work out the right side until both sides are exactly equal, and copy only from then on. The sound then stays the same to the bit, which our comparison can prove.
