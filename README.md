# Recovery firmware: Twisted Tracker v1.20.1

A second copy of the published v1.20.1 files (release assets of 2 December 2026, built from `1dff845`), kept apart from the
releases so that no build or release can replace it. Do not merge, change or delete this branch.

| Device | File | SHA-256 |
|---|---|---|
| **Tracker+** | `TrackerPlus_Twisted_1.20.1.ptf` | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` |
| Tracker Mini (untested) | `TrackerMini_Twisted_1.20.1.ptf` | `68df4dc30891afa0ec93794c3669b990d4c961ec056d324d5cf2c250b502264c` |
| Original Tracker (untested) | `PolyendTracker_Twisted_1.20.1.ptf` | `d1a45680cf9673b8722beb73860c6b384a49f1c1ac7f21192749e857c80ea174` |

Check: `shasum -a 256 -c SHA256SUMS.txt`

**Recover a Tracker+ that does not start**
1. Switch off and unplug. On the SD card, `/Firmware` must hold only `TrackerPlus_Twisted_1.20.1.ptf`.
2. Card in, power on, press the recessed reset button. The Tracker installs the file by itself.

Known fault in v1.20.1: choosing synth instruments can damage memory and crash (TWP-067). It is the recovery firmware
because it is proven to install through the reset button, not because it is fault-free.
