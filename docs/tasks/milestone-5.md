# Milestone 5: mono samples worked out once, text viewer (30 Dec 2026)

For ChatGPT's review. Branch `feature/mono-voices` `442827ea`, on `feature/milestone-4` `2dc59f37`. **Local builds only: no GitHub run, no package, not tried on a Tracker, not merged.** Use of the viewer: `docs/guide/Milestone_5_Viewer.md` on that branch.

## CE-003: mono samples worked out once, same sound
Not Polyend's version (it can click and changes the last bit of the sends, docs/tasks/milestone-4.md). Left and right stay two separate voices. For every block of 2.9 ms the right side compares its input and its state with the left's. If they are equal it takes the left's result; if anything differs both are worked out as before. This goes through all stages: player, bit depth, filter, volume, level meter. Stereo samples, stereo tails, stacked notes and random envelopes are always worked out in full.

| Eight tracks, instructions per block on the emulated Cortex-M7 | Before | After | |
|---|---|---|---|
| Mono, single shot | 172,439 | 112,845 | -35 % |
| Mono, forward loop, filter | 229,880 | 141,558 | -38 % |
| Mono, granular, filter | 238,236 | 145,734 | -39 % |
| Mono, Akaizer | 817,812 | 439,404 | -46 % |
| Stereo, single shot | 172,519 | 173,006 | +0.3 % |
| Silence | 92,397 | 92,716 | +0.3 % |

**Counts of the sample voices only; no CPU saving is claimed until it is measured on a Tracker.** Synths, effects and the mix are not part of it.

Same sound: 60 random runs in the suite (300 more during development) with notes, loops, streams with gaps, stereo changes and settings: 0 samples differ, on 67 % of the mono blocks the short way was taken. The same output on the firmware's compiler. A fault planted on purpose is found.

## CE-031: text viewer
File Manager > View on text, text pictures (ANSI, ASCII, NFO) and JPEG. From Polyend's `5cce87b6`, as a screen of its own; our picture folders keep their viewer.
- Changed from Polyend's: the character sets are in the firmware (20 KB), so nothing is copied to the card; damaged files cannot overflow numbers; UTF-8 text is not taken for a picture; long paragraphs can be scrolled; card errors are told; larger type for text.
- **Not taken over:** Polyend's one-time display of `project.nfo` when a project opens. It writes a marker file into the project folder on opening. To be decided.
- Test: 18 checks against a stand-in screen and card, 3,000 random scrolls, 20,000 damaged files.

## Memory (Tracker+), against Milestone 4
| | Milestone 4 | Milestone 5 | Left |
|---|---|---|---|
| ITC (fast code) | 128,648 B | 129,464 B (+816) | 1,600 B |
| DTC (fast data) | 357,764 B | 357,964 B (+200) | 2,484 B |
| External RAM | | 67,093,108 B | 15.4 KB |
| Flash | 15.23 % | 15.43 % | |

No new call from fast code into flash; deepest stack of the CRAFTY library unchanged, 7,272 B; start-up audit passed; Mini builds (ITC 129,456, DTC 358,228 B).

**Warning, original Tracker: 28 bytes of flash left.** Both features are for Tracker+ and Mini only. The next change in shared code can make its build fail, and the GitHub workflow builds all three models. **Suggested:** leave the original Tracker out of Twisted builds, as only the Tracker+ is released. Needs a decision before the next release build.

## Checks
Mandatory tests: 42 of 42 on the final tree (two new). All three models build. The whole suite was run with g++ 11, GitHub's version. That found one more fault of the kind that failed the v1.22.0 build, in Milestone 3's file recovery (missing include, no effect on the firmware); corrected on this branch.

## Found on the way: right side silent at the end of a streamed sample
Not new, in every version so far. In the last block of a streamed sample the left side closes the stream and the right side then finds nothing to play: up to 2.9 ms missing on the right. After a gap in the stream only the left side fades in. Left as it is, since correcting it changes the sound. **Suggested: correct it.** Needs approval.
