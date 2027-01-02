# v1.26.0: release candidate (2 Jan 2027)
**State: ready for one GitHub build, which needs Jamie's yes. Not built on GitHub, not published, not merged. Nothing new in it has run on a Tracker.** Instruction: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-02_v1.26.0_completion_and_v1.27.0.md. v1.25.0 is inside it, so this is the only version to install and test.

| | |
|---|---|
| Release branch | `release/1.26.0` `cc2da8d76604b3b2a976d65a48576d83379c60e9` |
| Firmware source | `a8df9245` (`feature/v1.26.0`); on top only version number and release checks |
| Mandatory suite, on `cc2da8d7` | **71 of 71** |
| Packaging, in a fresh clone from GitHub | **14 of 14** |
| Firmware of the rehearsal | SHA-256 `fdf2ba26b6d45a4211871537684086050bca22b41d44fb01840abc32c1294b64`. GitHub's own will differ (another compiler package) |

About the rehearsal: this workspace may not use two of GitHub's download ways. The published v1.23.1 came over the REST interface with its required hash, and its linker map from its published symbols instead of the build's artifact. GitHub's own run uses the usual way.

## Freeze: the three corrections
| Asked | Now |
|---|---|
| **Patch first** | The synth's patch, its volume, sends and macros, and a record of what it needs (wavetables, banks, presets, DX7 voices) are written into the project (`patterns/frozen_N*`) and read back, then the notes, and only then is the pattern changed. Anything fails: **the notes stay, the sample is loaded**, a message says what was wrong |
| **Archives** | Check, Collect All, ZIP, backups, Restore and Relink follow the frozen sounds: the wavetable files go along even if no synth plays them any more. On a card where another file has that name, the restored project finds its own. Older firmware refuses such an archive ("needs newer firmware") instead of leaving something out |
| **Later edits** | Unfreeze compares every step with what Freeze left. Changed: it tells how many steps and **replaces nothing** until the player chooses **Free Tracks** (old notes on empty tracks, new ones stay), **Replace**, or Cancel. Undo is stored first. If a synth sounds different by now: **Old Sound** or **Keep** |
| **Identity** | A checksum of the sample's whole audio, not its length. Renamed, copied or moved: found. Another sample of the same length: not taken for it; in the very same place it is told and asked about. Two freezes that sound the same: each gets its own notes |
| **Places** | 48 freezes for each project, no longer one for each instrument. None is thrown away while its sample is in the project |

Tests: 28 checks of Freeze and Unfreeze themselves, with the card failing at each of 40 writes; 4,000 random patterns with one random edit each, every one seen; frozen sounds through archives to the same, an empty and a contrary card, with the sound equal to the bit, on FAT32 and exFAT; 42 power cuts in the store.

**Files of the earlier development version** of Freeze (never built) are not read as freezes.

## Saving: the last correction (2 Jan, 09:15)
| | |
|---|---|
| **Was** | A failed copy of a frozen or snapshot file was not reported: the save ended as if all was well |
| **Now** | It fails the save: **Project NOT saved**, the project stays open and "not saved", no automatic backup. The same for song data, Break Lab data, mixer snapshots, sounds record and synth patches |
| **Old files** | New ones are written beside them, read back, and exchanged only when all are there. After a power cut: the old set or the new one |
| **Damaged already** | Replaces nothing and doesn't block saving |

Tests: 99 power cuts, a full card, each of the 8 copies failing once, save, Save As, duplicate, restore from an archive.

## Memory, stack, processor
| | v1.25.0 | v1.26.0 |
|---|---|---|
| ITC of 131,064 | 129,792 | 130,408, **656 free** |
| DTC of 360,448 | 359,020 | 354,944, 5,504 free |
| OC of 32,768 | 28,840 | 30,376 |
| External RAM | 23 KB free | 40.6 KB free |

Sample memory unchanged. Stack unchanged, deepest 7,272 B (CRAFTY library, the known exception). Start-up check passes. No new call from fast memory into flash. Tracker Mini builds. **Processor: not measured on a Tracker.**

## Limits
As in review-package-2027-01-01b.md, section 6, and: a sample that was edited after freezing is asked about only at its original place; Old Sound replaces the synth's present sound, which Undo doesn't bring back (the guide says: save it first).

## Next
One GitHub build of `release/1.26.0` `cc2da8d7` with Jamie's yes, then his session with docs/tasks/release-1.26.0-checklist.md.
