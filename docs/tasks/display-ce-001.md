# CE-001: faster display, three versions compared (30 Dec 2026)
Asked for by Jamie, 30 Dec 18:10. **Version C, in our own form that takes no sample memory: recommended, and provisionally approved (30 Dec 19:59).** Not yet run on a Tracker. Plan for that: docs/tasks/hardware-test-next.md; the free external RAM is 44 KB again: docs/tasks/milestone-7.md.

| | What | Where |
|---|---|---|
| A | The display code as it is | `feature/track-count` `dbbb24af` |
| B | A, with its commands sent in the background and no questions to the chip while nothing changes | modelled only; no firmware code written |
| C | Polyend's whole rework (`9d6d10ae`, `72ef6e46`, `5425d7f8`, `72c93d0d`, `7ad3e702`), changed to need no sample memory | `feature/display-full` `1eea8ad5` |

## The 96 KB
**All of it recovered: sample memory is the same as in A.** The start-up logo and font buffers (50 KB, used for moments) borrow the shared work buffer; the picture is put together in the copy of the chip's list instead of two buffers of its own (16 KB); room for the controls' lists is 44 KB instead of 56 KB. If that ever ran out, lists of hidden controls make way and are built again when shown.

| Tracker+ memory | A | C |
|---|---|---|
| Sample memory | – | unchanged |
| External RAM still free for later features | 15,756 B | **3,148 B** |
| ITC | 129,792 B | 129,792 B (+0) |
| DTC | 358,068 B | 358,224 B (+156) |
| OC RAM | 27,268 B | 28,840 B (+1,572) |
| Deepest known stack chain | 7,272 B | 7,272 B |

The price is 12.6 KB of external RAM that was free. The Mini builds as well (13,428 B free).

## Measured on the Tracker+ (version A only; `fc60c05`, Jamie's log of 23 Dec)
- The display takes 41–53 % of the main loop's time in every long window; mean 30.5 us a pass, longest 2,020 us. 16,847 passes a second.
- Audio in the same 696 s: mean 20.5 %, peak 62.4 %, 0 overruns, 0 late, 0 underruns. Longest gap for SD streaming 791 ms, not caused by the display.

**There are no hardware figures for B and C.**

## Emulated
Each version's display code and controls, built with the firmware's compiler, on an emulated Cortex-M7 with a model of the display chip (`tools/perf/display`). Bus and loop times come from the hardware log; two cycles an instruction and the chip's own speed are assumptions. Check of the model against the log for A: 29 us a pass (measured 30.5), 49 % of the loop (41–53 %), longest pass 1.5 ms (2.0 ms). Audio load 20 %; in brackets 80 %.

| | A | B | C |
|---|---|---|---|
| Panel refresh | 54.1 Hz, fixed | same | same |
| Pattern scrolling at 100 steps/s, pictures a second | 54 (40) | 54 (54) | 54 (54) |
| Step to picture, playback at 172 BPM | 13 ms (25) | 13 (18) | 12 (16) |
| Playback step until pattern, timer and title are all shown | 49 ms (58) | 49 (51) | **11 (12)** |
| Encoder step until bar and its label are both shown | 28 ms (28) | 29 (29) | **11 (10)** |
| 8 labels changed one by one, until all shown | 139 ms (140) | 139 (140) | **9 (10)** |
| Opening a screen | 12–17 ms (26–31) | 15–18 (19–23) | **8–12 (9–12)** |
| A list moving by 20 entries | 491 ms (494) | 490 (490) | 471 (473) |
| Display's share of the main loop, nothing changing | 49 % (49) | 1 (1) | 1 (1) |
| The same, playback / fast scrolling | 50 / 51 % (52 / 48) | 2 / 22 (4 / 31) | **1 / 5 (2 / 14)** |
| Longest hold of the main loop by the display | 1.5 ms (6.2) | 0.2 (0.8) | 0.3–0.5 (1.2–2.2) |

- **Audio deadlines:** the display never runs in the audio interrupt in any version, so audio load and the CPU percentage shown should not change. C's transfer uses DMA channel 5; audio uses 0 and 1. The effect of that on the bus can only be measured on the unit.
- **SD streaming:** reading runs in the main loop, which C holds for shorter times. No dropouts are recorded with A, so none can be shown to go away. The long gaps (791 ms) stay: they have another cause (TWP-077).
- **Tearing:** all versions change the picture between two panel frames. A shows half-finished states (bar first, label a frame or two later); C shows them together.
- **CRAFTY, SUB2, samples:** no engine, sequencer or project code is touched. They count here only as audio load; their real effect needs the unit.

## Same pictures
400 random actions (screens, labels, bars, patterns, lists) end in exactly the same 40 pictures in A, B and C. C passes also with every 7th background transfer failing and with half its list memory. Now a mandatory test (`test_display.sh`).
One intended difference: when a picture is too full for the chip, A leaves out every control after that point; C leaves out only the one that does not fit.

## Faults found in Polyend's version and corrected
1. At start-up the first picture could be written into the list the chip was about to show.
2. After a failed background transfer the missing part was never sent again, and the error stopped every DMA channel, audio included.

## Why not B
It frees the main loop, but nothing on screen appears sooner at normal load, and C now costs no more sample memory than B. B stays the fallback if C's rework shows a fault on hardware.

## Limits
Real transfers, the panel, start and battery screens, the image viewer, screenshots, brightness and rotation are not covered by the emulation.

## In the next consolidated hardware test (no build of its own)
One extra image: the same firmware with A's display, so that the only difference is CE-001.
1. Same busy project (samples, CRAFTY, SUB2, one long streamed sample) for 3 minutes on each image; send both `/TwistedPerf.txt`. They give display time, loop speed, audio peak, late blocks, stream gaps and C's `display:` line (transfer failures, controls left out).
2. On each: scroll fast through a long pattern, turn a Mixer encoder quickly, switch between Pattern, Song and Mixer while playing. Which feels quicker? Any flicker, missing text or wrong picture?
3. On C: change theme and font, open a picture and a text file, take a screenshot, restart.

**Adopt C if** the display's share clearly falls, audio and stream figures are no worse, `send_failures` is 0 and step 2 is seen as better or equal without faults. Otherwise keep A.

Tests: 44 of 44 with GitHub's compiler version (g++ 11); no new calls from ITC to flash; start-up audit passed.
