# Milestone 9: presets, browser, single slices, reverb spaces (31 Dec 2026)
For ChatGPT's review. `feature/milestone-9` `b0244531`, on `feature/milestone-8` `5916b92d`. Built and tested on the computer, **not on a Tracker**; no GitHub build, nothing merged. Use: `docs/guide/Milestone_9_Sounds_and_Slices.md` on that branch.

## Why the wavetable list jumped
Not the list: the jog wheel. It is read every 0.1 s and accelerated: 2 clicks gave 2, 2½ gave 9, 3 gave 14, 4 gave 26; SHIFT then raised that again, up to 100, and stepped whole folders. Right for a level, wrong for a list. Lists now count the wheel's own clicks (`BrowseStep.h`). Levels turn as before.

## In it
| ID | What |
|---|---|
| **TG-111** | Folder, File and Status rows as designed; no new patch parameter, no format change |
| **TWP-078** | Fixed: the list in use stays whole during a re-scan and after a read error |
| **TWP-079** | Fixed: a number is given out only once it is safely in the index; a cut last line is finished; an unreadable index gives out no numbers and is not written to. Also: another card's index is noticed |
| **TG-156** | One click one item, SHIFT ten, in every synth list: wavetables, CRAFTY library, Preset lists of all engines (SUB2 and DX7 too), saved patches. Loading waits 0.15 s until the list rests. Favourites for wavetables and CRAFTY presets, one file on the card |
| **TG-153** | 1,536 new presets in 13 new banks: 2,048. The first ten banks are the same files, byte for byte |
| **TG-155** | Break Lab, single slices: the released Akaizer stretch by percent or note value, grain size, Keep Time, play, reset with undo |
| **TG-018, TG-020** | Assessed and built with it: pitch, filter, bits, attack, decay, copy to all |
| **TG-154** | 53 impulse responses in 8 folders, calculated by `tools/impulses/make_impulses.py`, nothing recorded or copied. New effect **Long Reverb** |

**Found on the way:** Convolution Reverb uses only the first 0.56 s of its file, too short for a hall. Long Reverb is the same effect worked out at 1/2 or 1/4 of the sample rate: 1.1 or 2.2 s, nothing above 10 or 5 kHz in the reverb. Convolution Reverb is unchanged.

## Assessment: SUB2, DX7, plugin synths
All show their presets in the same list of the patch editor, so they have the new stepping already; plugin synths get it when their host is released. Their presets sit in the firmware or in a loaded bank: nothing to wait for. Missing for them: favourites. The store takes any kind of name, so this needs only a mark in the list and a way to step through marked ones. Left for the next step (TG-156 stays partly open), with DX7 banks as folders.

## How the new presets were made
57 new designs, 2,000 and more candidates, each played on the real engine: level, peak, DC, attack, tail, low end and tuning as for the first 512, and new: an octave higher, a soft note, and no sound closer than the known limit to **any** other preset played on the same note, not only in its own bank. None costs more processor time than the costliest factory preset (emulated). **Chosen by measurement, not by ear.** `make_library2.py` makes the same files again.

## Checks
| Check | Result |
|---|---|
| Mandatory tests, GitHub's compiler version | **49 of 49**, 2 of them new, several extended** |
| Wavetable list on a mock card | A re-scan at every step, a read error at every entry, a write stopped at every change, an index cut at each of its last 40 bytes, 4,100 files, another card's index, a file renamed in the middle of a walk |
| Waves from a file, against v1.22.0's loader | 1,584 kinds of file: identical |
| CRAFTY library screen itself | All 23 banks and 2,048 names; fast turning reads nothing from the card; favourites across restarts |
| Break with nothing done to a slice | Sample for sample as before |
| Stretch of a slice | Sample for sample the released Akaizer |
| 150 random breaks, 16,000 random presses | The original is never written to |
| Impulse responses | Format, level, decay, gates, no two alike; each through both reverbs |

| Memory, Tracker+ (local build) | Milestone 8 | Milestone 9 |
|---|---|---|
| ITC | 129,792 B | 129,792 B, no new call into flash |
| DTC | 358,288 B | 358,408 B (2,040 free) |
| External RAM free | 38,068 B | 32,164 B (favourites, second list of files, one-level undo) |
| Deepest known stack chain | 7,272 B | 7,264 B |

The Mini builds too (DTC 358,648 B). Card space: 7.4 MB impulse responses, 0.3 MB presets.

## Format
Break Lab's settings file, not in any release yet, carries the slice changes (its mark is now `TLB2`). New files: `Crafty/Favourites.txt`. Nothing else changes; older firmware reads everything as before.

## Not known until it runs on a Tracker
The feel of the wheel, how the presets sound, how long Long Reverb and a stretched break take (both work in steps, off line).

## Changed outside the features
The release script expects 23 banks with 2,048 presets and adds the impulse responses to the card zip. The GitHub workflow installs `python3-numpy` for their check.
