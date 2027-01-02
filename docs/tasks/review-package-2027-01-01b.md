# Checkpoint after the second review, night of 1 to 2 January 2027
Answers docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_second_review.md. Goes on from review-package-2027-01-01.md, whose sections 4, 6 and 7 stay valid unless changed here. All of it is **tested on the computer only**. Nothing was built on GitHub, published or merged.

## 1. Branches and commits
| What | Branch | Commit | Mandatory suite |
|---|---|---|---|
| **v1.26.0** | `feature/v1.26.0` | `a60d7012` | **69 of 69** |
| **Plugin test firmware** | `diag/plugins` | `b3a745b9` | **64 of 64**; all seven plugins and the synth pair: 0 failed |
| v1.25.0, waits for Jamie's test | `release/1.25.0` | `b687f922` | unchanged |

`feature/slices-64` has ended: its corrections are in v1.26.0.

## 2. 64 slices (review, section 2)
| Point | Now |
|---|---|
| `toProject()` and a bad companion | **Unreadable:** the project is not saved, and nothing of the saved one is touched; the same again when the card reads. **Missing or damaged:** what memory has is written in full. Only if an instrument's slices are lost for good is the save refused, naming it; saving again accepts the loss |
| Recoverable data | If the project's own file still has the lost ones, they are taken from there and play again. Damaged files are kept as `.bad` |
| Replaced instruments | **The concern was right.** An entry was recognised by length and first 48 only. Now the instrument's own file carries a 16-bit check of its slices 49 to 64, and only the entry with that check is used. No mark in the file: no further slices, whatever lies beside it |
| Interrupted saves | The project's file keeps all earlier entries until every instrument is written, also over two and three cut saves in a row |
| Export, Collect All, ZIP, restore | Same check; Check Project uses it too |

Tests: 400 project cases with a missing, damaged or unreadable companion; same length and same 48 with 48, 52 and 64 slices, cut off at every step; 300 series of cut saves. 1,773 power cuts in all. Five faults put in on purpose were found; a sixth change made no difference, as the line it removes is a second safeguard.

## 3. Plugins (review, section 3)
| Point | Now |
|---|---|
| Nullable fence and watchdog | **Gone.** Both are linked, not optional: a firmware without them does not build. `guardedCall()` refuses a call without fence or without a stack of its own. The engine also asks before every call whether fence, self-test and watchdog are good |
| Unprotected running | Only with `TW_PSYN_UNPROTECTED_TEST`, which stops a firmware build with an error. One computer test uses it |
| Memory of the tests | Used within one call of the main loop. The only other user then is the sample preview in the audio interrupt: while it streams, no test and no trial run starts |
| Boot loops, identity, versions, missing plugins, sample memory without plugins | Unchanged, tests passed |

Ready for review. Hardware order as in the review: watchdog, self-test, one plugin, several, load and recall. OXIDE still needs a sample store of its own.

## 4. New in v1.26.0
| ID | What | Where |
|---|---|---|
| **TG-119** | **Freeze and Unfreeze** | Pattern, Render Selection |
| **TG-135** | **Bounce without the master** | same, Sound: No Master |
| **TG-121**, partly | **Master EQ in exports**, off by default. In software, in the exporter: no processor time while playing, no fast memory | Master, EQ, In Exports |

**How Freeze answers the review:** the sum of the parts before the master. Level worked out from track volume, mix and instrument volume: within 0.01 % for every setting; rendered once more, lower, if it would clip. The sample begins with the first step's block, so the note lands where the first step was. The ending is rendered until it is silent, 10 s at most. Notes, effects and tempo of the place are kept with the project (`patterns/frozen_N`), written before anything is replaced. The synth's sound is saved as a patch. Undo works. Automatic names.

## 5. Memory
| | ITC of 131,064 | DTC of 360,448 | OC of 32,768 | External RAM free |
|---|---|---|---|---|
| **v1.26.0** | 130,408 (656 free) | 354,944 (5,504 free) | 30,376 | **41.6 KB** (was 8.9) |
| Plugin test | 129,792 | 359,704 | 28,840 | 20 KB |

- 32 KB came from Undo of patterns: still about 70 to 220 changes (before 80 to 250; Polyend: 19).
- **ITC:** a scan of all 781 functions there found 66 B that only the main loop uses. More room means moving code that runs in the audio interrupt, or overlays. Nothing of that kind was done.
- Stack: no change. Start-up check passes. No new call from fast memory into flash. Tracker Mini builds.
- **Processor:** still no measurement on a Tracker.

## 6. Limits
- Freeze: sounds held from before the selection are missing; the ending is cut when the pattern comes round; reverb and delay effects of the pattern are not in the sample; ducking goes by track. A sample that starts on a silent track is faded in over one block (2.9 ms), as every sample on the Tracker: a very hard attack may be a touch softer.
- EQ in exports: close to the chip's curves, not measured against it.
- New conditions: older firmware plays these notes every time. Said so in the guide.

- Tidy Up Backups: if the power goes while it deletes, at one unlucky place, one file can lose its long name. It is then left where it is (space only, nothing of a backup is missing). Found by the archive test with its larger sample project; not new.

## 7. Open
Drawing envelopes by hand (TG-115), live master EQ and EQ for each part (TG-121, 122, after a processor measurement), multisamples, matrix, preset browsing across synths (CE-021), OXIDE. **238 items in the register, none lost.**

## 8. Proposed v1.26.0
Everything above and in the first package. I propose to close it here and review it, so that the hardware test does not grow further.

## 9. One hardware list for v1.26.0, 10 checks
1 a busy project, then `/TwistedPerf.txt`. 2 Ducking at 170 BPM. 3 a snapshot with All and a fade. 4 two Performance scenes while it plays. 5 conditions `4/4` and `TrL`. 6 morph between two CRAFTY presets, then two of SUB2: any jump? 7 an instrument with 64 slices: save, restart, play slice 60. 8 **Freeze a CRAFTY part: as loud, in time? Then Unfreeze after a restart.** 9 export with EQ In Exports on, against what you hear. 10 the same project in the old firmware and back.

## 10. Decisions
- **ChatGPT:** review `a60d7012` and `b3a745b9`.
- **Jamie:** the 12 checks of v1.25.0. After the review: one GitHub build of v1.26.0.
