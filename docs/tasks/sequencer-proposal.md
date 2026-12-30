# Sequencer and Song Mode: assessment and proposal (30 Dec 2026)

**Approved by Jamie on 30 Dec 2026, 11:57, and built: docs/tasks/milestone-4.md.** Two corrections found while building: song sections, their names and both loops (TG-089, 090, 091) were already in v1.20; and earlier editors left the length bytes of tracks 9 to 16 out of date, so per-track lengths needed a mark in the pattern after all (four bytes that every firmware writes as 0).

_As proposed:_ Read from the source of `feature/milestone-3`; no speed was measured.

## What the code already allows
- **Each track has its own length in the pattern file.** The firmware always reads track 1's and writes it to all 16. Per-track length (TG-069) and polymeter (TG-070) therefore need no new file format, and every pattern made until now has equal lengths and plays as before.
- The player keeps a position for each track already.
- Pattern changes on screen share one undo (20 steps), so new pattern tools get undo for free.
- Tools that change the pattern when you press a button cost nothing during playback. Only per-track length, conditions, slice weights and queueing touch the audio interrupt.

## Proposed first set
| ID | What you would get | Runs while playing? | File format |
|---|---|---|---|
| TG-071, 072 | Rotate or shift the selected notes, with wrap | No | Same |
| TG-075 | Humanise: timing and volume, 0 to 100 %. Uses the same micro-move as Groove | No | Same |
| TG-076, 077 | Pattern Mutate: a variation of the selection. Choose what may change (notes, order, volume, effects) and how much; single steps can be locked while you work | No | Same. Locks are not saved |
| TG-080 | Rolls that speed up or slow down, written as steps and micro-moves | No | Same |
| TG-069, 070 | Length per track, polymeter | **Yes, small** | Same |
| TG-090, 091 | Loop a range or a section of the song | Yes, small | Same |
| TG-089, 093, 094 | Name song sections; copy and move them whole | No | Our own song file, next version |

## Points to decide
1. **Older firmware and per-track length:** v1.21.0 and Polyend's play all tracks at track 1's length, and give all tracks that length if you change it there. Notes are not lost. Acceptable?
2. **When does a pattern with different lengths end?** Proposal: when track 1 ends, as now. The others run through and start again with the next pattern.

## Later
| ID | Why later |
|---|---|
| TG-078, 082 | New conditions and slice weights need new step commands. Older firmware does not know their numbers |
| TG-074 | Groove templates on the card; follows Break Lab's Groove (TG-026, 027) |
| TG-079, 081, 085, 086, 087 | After the first set |
| TG-083 | Changing a synth preset on a step loads a patch in the audio interrupt: needs a preloading design first |
| TG-084, 095 to 099 | Not assessed yet |
