# Milestone 6: streamed stereo, number of tracks (30 Dec 2026)

For ChatGPT's review. **Local builds only: no GitHub run, no package, not tried on a Tracker, not merged. Not in v1.22.0.**
- `feature/stream-stereo-fix` `72902424`, on `feature/mono-voices` `442827ea`: TWP-084, original Tracker retired
- `feature/track-count` `dbbb24af`, on top of it: CE-047. Use: `docs/guide/Milestone_6_Track_Count.md` on that branch

## TWP-084: the right side of streamed samples (approved change of the sound)
**Cause.** The left side drives the stream. It closed it, or started the next note, within its block of 2.9 ms; the right side is worked out after it and then found nothing.

| When | Before | Now |
|---|---|---|
| The sample or its release ends | Right side silent for the rest of that block | Plays to the end, like the left |
| A streamed note is cut off by the next one | The old note's last bit missing on the right | Fades out like the left |
| After a gap in the stream, or a start beyond the part kept in RAM | Left fades in over 32 samples, right starts at full level | Each side fades in |

**Correction.** The right side reads the stream as the left found it at the start of the block, and each side has its own fade-in. Mono streamed samples had the fault too.

**The intended difference in sound** is on the right side only, in those moments only. Samples in RAM and synths are not touched.

**Verified** with the firmware's own stream manager, in 60 random runs (100 during development) with late card reads, cut notes, loops, reverse and stereo:
- samples in RAM: both sides as before, to the bit; streamed samples: the left side as before, to the bit
- with left and right of the samples changed over, the outputs change over exactly. The old version fails this in every run
- sharing mono samples (CE-003) gives the same sound as working out both sides, now also through gaps and ends

## CE-047: projects with 4, 8, 12 or 16 tracks
Config > Project Settings > Max tracks. From Polyend's `d917732d`: hidden tracks are silent and kept, in the Pattern and Song screens, Performance mode, mixer, stems and .it export.
- **Conflict solved:** Polyend raises the project file's version for it. Ours stores it in a byte that was unused and 0: the version stays, a project with 16 tracks is saved as before, and older firmware opens the others with all 16 tracks (the hidden ones are heard there). The setting of a project saved by Polyend's newer firmware is read.
- Adapted: Break Lab's Groove, section marks, block colours, solo and copied track lengths keep to the visible tracks.
- 600 random projects with 4, 8 or 12 tracks: no note from a hidden track, samples or MIDI. With 16 tracks 3,000 random projects play as before, note for note.
- The menu test found that the Project Settings menu had no place for the new item; corrected.

## Original Tracker retired
`make all` and the GitHub workflow of these branches build Tracker+ and Mini. The source and `make original` stay, unsupported. Last source known to build for it: `442827ea`. The v1.22.0 build is not changed.

## Memory (Tracker+)
| | Milestone 5 | Stream fix | Track count | Left |
|---|---|---|---|---|
| ITC (fast code) | 129,464 B | 129,680 B | 129,792 B | **1,272 B** |
| DTC (fast data) | 357,964 B | 357,964 B | 358,068 B | 2,380 B |
| External RAM | 67,093,108 B | same | same | 15.4 KB |

Local figures; GitHub's come out 4 B higher in DTC. No new call from fast code into flash, stack unchanged at 7,272 B, start-up audit passed. **Warning:** fast code memory is getting short; the next change to the audio path should free some first.

## Checks
Mandatory tests with g++ 11: stream fix 42 of 42; track count 43 of 43, both on the final tree. Not measured: anything on a Tracker, CPU load. **For the next consolidated hardware test:** the CPU load of mono samples (CE-003) with the profiler, on the same project as before; stereo streamed samples at their end and with a fast retrigger.

## Upstream items assessed
| ID | Finding | Suggested |
|---|---|---|
| CE-001 faster display | Polyend's rework (`9d6d10ae` and four more) takes 96 KB from the sample memory. That is ruled out here | First find 72 KB elsewhere, or take only the sending in the background (`72ef6e46`). **Decision** |
| CE-007 faster loading | Opening without a copy of all samples is in our source since v1.20 | Done |
| CE-033 texts and fonts on the card | Its gain is program memory for the original Tracker. The Tracker+ uses 15 % of its own, and texts would be missing without the card files | Leave out. **Decision** |
| CE-035 effects on demand | Ours looks for effects when the Sample Editor opens, not at start-up, up to 128, and shows them by name. Polyend's replaces the list by a file browser | Done; keep ours |
