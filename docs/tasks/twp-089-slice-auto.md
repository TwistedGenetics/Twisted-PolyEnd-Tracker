# TWP-089: Slice Auto misses hits in fast breaks
**State: repaired on `fix/slice-auto`, on top of the published v1.23.1. Computer-tested; not on a Tracker, not built on GitHub, not in a release branch. For ChatGPT's review.** Found by Jamie on v1.23.1 (31 Dec 2026): an Amun Re break, 1 bar at 172 BPM.

**Cause (Polyend's original detector, `mtSliceDetector`):** after every hit it ignored 10,240 samples, 232 ms. A 1/16 note at 172 BPM is 87 ms, a 1/8 note 174 ms. It also listened in blocks of 46 ms. So the nearer hits were never marked, however loud.

**Repair:** Slice Auto uses Break Lab's hit finder (hits from 30 ms apart) at sensitivity 70. Nothing changes until Slice Auto is pressed again; slices in saved projects stay.

| Made-up breaks, 20 of each, plain and squashed | Old: hits found | New |
|---|---|---|
| 1 bar at 172, ghost notes | 17 to 21 % | 83 to 84 % |
| 1 bar at 172, rolling | 23 to 24 % | 92 % |
| Two-step 174 | 44 % | 100 % |
| Funk 136, swung | 25 to 29 % | 97 to 98 % |
| Slow 102, noisy | 33 to 38 % | 100 % |

Every kick and snare is found; 1 slice invented in all. Placed within 6 ms (the old one was judged with 40 ms). What is still missed are ghost notes buried in the tail of a snare. **No real break has been tried.**

**Also changed:** the old slices stay until the new ones are ready, and if the card can't be read (before, they were lost); silence in front of the first hit gets no slice; a sample shorter than 232 ms works; at most 4 card reads in one go for a streamed sample.
**Unchanged:** Break Lab and Akaizer: the finder gives the same hits, positions and strengths as before in 3,000 random samples. No sound, project format or sample memory changes.

| Memory (local build) | v1.23.1 | with the repair |
|---|---|---|
| ITC | 129,792 | 129,792 |
| DTC | 358,472 | 358,416 |
| External RAM | 67,076,708 | 67,070,860 |
| Deepest stack chain | | no change |

Commit `93c9c846`. Mandatory tests 54 of 54, start-up audit passed (31 Dec). Test: `tools/fx/test_auto_slice.py`.
**To accept on the Tracker (one step, with the next package):** Slice Auto on the same break marks every kick and snare; Beat Slice plays them in time.
