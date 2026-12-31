# Next consolidated hardware test: display (CE-001) and mono samples (CE-003)
**Taken into docs/tasks/release-1.23.0.md (31 Dec) as its optional part; use that one.** Plan only. It belongs to the first package after v1.22.0; no build is made for it alone (Jamie, 30 Dec 19:59).

**Images in one package:** the candidate (new display, new mono voices) and one comparison image with the older display and the older sample voices, both with the performance log, everything else the same. Display and mono voices don't touch each other's figures: the display shows in `main_loop: display`, the voices in the audio figures.

| Step | On both images | Read from `/TwistedPerf.txt` |
|---|---|---|
| 1 | Project M: 8 tracks of **mono** samples, long notes, no synths, 2 minutes | Audio mean and peak: the real saving of CE-003 |
| 2 | Project B: samples, CRAFTY, SUB2, one long streamed sample, 3 minutes | Audio peak, late blocks, stream gaps, `main_loop: display`, passes a second |
| 3 | While B plays: scroll fast, turn a Mixer encoder, switch Pattern, Song and Mixer | The same, and what Jamie sees |

Then once, on the candidate only: change theme and font, open a picture and a text file, take a screenshot, restart. Its `display:` line must show `send_failures 0`.

Projects M and B are the same files on both images, played in the same order. Emulated figures (CE-003: 35 to 46 % fewer instructions in the sample voices; CE-001: docs/tasks/display-ce-001.md) are expectations, not results.
