# Milestone 10: review package (31 Dec 2026)
Branch `feature/milestone-10` `69a2d7a9`, on v1.23.0 `29d76f2c`, which is unchanged. **For ChatGPT's review.** Computer tests only: nothing here has run on a Tracker. No version number yet: it comes with the release branch, together with any fault found in Jamie's v1.23.0 test.

## What it adds
| ID | What | Where |
|---|---|---|
| TG-014, 015 | Hears kicks, snares and hats; coloured markers; can be set by hand | Break Lab page 3, **Drum** |
| TG-030 | 8 jungle, roller, Amen and garage beats from the break's own slices; each press another take | Break Lab page 3, **Beat**, **Write Beat** |
| TG-025 | A second break's kicks, snares and hats under the first's | Break Lab page 6, **Layer** |
| TG-042, 043 | Finds a sample's note and tunes it so that C plays a C | Instrument Parameters, **Shift + Finetune** |
| TG-106 | Searches all 2,048 CRAFTY presets by a part of the name | CRAFTY library, **Search** |
| TG-005 | Copies the saved open project to `Project Backups` | File Manager, **Shift + Back Up Project** (button 6) |
| CE-032 (part) | Says when the CRAFTY library on the card is older than the firmware | CRAFTY library |
| TG-048, 055 to 058, 063 | Five sample effects and the Wavetable Maker | docs/tasks/creative-additions.md |
| TG-079, 081, 082 | Ratchets, Random Slices | Pattern Tools |

TG-129 and TG-132 turned out to be in the stock mixer already. In the CRAFTY library button 1 was **Bank -**: this is now Shift + **Bank +**, and Left as before.

## Memory and speed against v1.23.0
| | v1.23.0 | Milestone 10 |
|---|---|---|
| ITC | 129,792 | 129,792 B; same functions, no new call into flash |
| DTC | 358,440 | 358,440 B (Mini 358,680) |
| OC RAM | 28,840 | 28,840 B |
| External RAM, program part | 67,076,708 | 67,082,252 B (+5.4 KB; nothing taken from sample memory) |
| Deepest CRAFTY library stack | 7,264 | 7,272 B: the accepted exception, to the byte |

Nothing new runs in the audio interrupt. The live Akaizer is not touched. No project format changed.

## Checks
- **Full suite: 54 of 54**, on the final firmware source. Builds for Tracker+ and Mini. Start-up audit passed, on-screen text check passed.
- Search on the real 2,048 presets; a card with one bank missing.
- Layer: kick under kick and snare under snare, sample for sample as calculated; what is saved is what was heard; hits without a layer stay as they were to the bit; half-rate samples; samples that can't be read.

## Risks
- **Drum recognition** was only tried on made-up drums (16 of 400 wrong). Real breaks with kick and hat together will be harder; **Drum** corrects a slice.
- **Layer:** the setting is not kept with the project; **Save New** writes the result. A hit is laid under from its marker, so a marker that sits late sounds late. The other sample must lie outside the Sample Editor's memory, otherwise the page says "can't": load it as Stream.
- **Back Up Project** takes card time and space, like Save As, and copies the last saved state.
- **Search** reads 2,048 names from the card. The time on the unit is not known.
- DTC stays the next limit (about 2,000 B free).

## Hardware checklist, for later (one package, after v1.23.0)
1. Break Lab on a real Amen: are most colours right? Correct one with **Drum**.
2. **Write Beat** twice on an empty track: two takes of the same beat.
3. **Layer** with a second break or a single kick; Play; **Save New**; the new instrument plays the same.
4. **Shift + Finetune** on a bass sample: C plays a C.
5. CRAFTY library, **Search** "reese": results within a few seconds, one loads, one becomes a favourite.
6. **Back Up Project**, then open the backup.
7. Pattern Tools: Random Slices and Ratchets, then Revert.
8. Each new sample effect once, by ear.

## Not in it
Plugin synth host (`feature/psyn-prototype`): still separate, waits for the review of its freeze guard.
