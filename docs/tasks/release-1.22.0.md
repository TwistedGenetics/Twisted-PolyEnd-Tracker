# Release 1.22.0: package for independent review (30 Dec 2026)

**Scope approved by Jamie on 30 Dec: Milestone 2 plus the card fix TWP-083. Not built on GitHub, not merged, not published.** The GitHub build and the publication each need his approval.

- Branch **`release/1.22.0`** `6b2435d5`, firmware source **`b8b385e7`** unchanged (`core`, `synth`, `platforms`, `util`, build files). On top: version number, texts, manual, release checks.
- `b8b385e7` = `1377bca1`, provisionally accepted by ChatGPT, plus two commits for TWP-083: a half-written exFAT folder entry is passed over instead of ending the folder.
- Contents: docs/tasks/milestone-1.md, docs/tasks/milestone-2.md, ISSUE_REGISTER TWP-083 (`perf/phase0-1`).

## Review, please
1. TWP-083: `1ea1adc4` on `fix/exfat-half-written-entry`, the same change in `b8b385e7`.
2. The release checks, which had to change because 1.22.0 is a new source, not a rebuild of an accepted image:

| Check | v1.21.0 | v1.22.0 |
|---|---|---|
| Source | Same as `fc60c05` | Same as `b8b385e7` |
| Memory | Same as the accepted image | Exactly the reviewed numbers, to the byte (`memory_check.py`) |
| Fast RAM | Same size, no new call into flash | No new call into flash; the size is under Memory |
| Differences from v1.21.0's image | None allowed in RAM | Listed for the reader |
| Everything else | | Unchanged, also publishing |

## Checks on this branch (local build, same compiler as GitHub)
| Check | Result |
|---|---|
| Mandatory tests | 33 of 33, on the full release tree |
| Memory | ITC 128,392 of 131,064 B; DTC 356,524 of 360,448 B; external RAM 16.4 KB free. As reviewed, to the byte |
| Fast RAM | No new call into flash compared with v1.21.0 |
| Stack (CRAFTY library chain) | 7,272 B, unchanged |
| Start-up audit (IR-013) | Pass |
| Release tools' own tests | All pass, including refusing wrong files, tags and commits |

Only the GitHub run can do the comparison with v1.21.0's stored image. Its files must still be there: GitHub keeps them for a limited time.

## Not done
Convolution Reverb's speed on the unit, how the new screens look, CPU load and audio deadlines. No hardware test of anything new since v1.21.0. MIDI clock in and out stays untested.

## Jamie's check, one list for v1.21.0 and v1.22.0
v1.22.0 contains v1.21.0's synth code unchanged, so steps 1 to 5 also answer the 8 outstanding checks of v1.21.0, with one installation. If anything fails, note the step and send `/TwistedCrash.txt` if there is one.

1. Install. Config > Firmware shows 1.22.0. Copy the `Effects` folder to the card.
2. Play an existing busy project for 3 minutes; CRAFTY and SUB2 play.
3. Load a CRAFTY factory preset, then a saved preset that uses an external wavetable.
4. Browse wavetable presets while it plays; listen for glitches.
5. Edit > Save As, reload that patch. Save the project, restart, and check the sounds come back.
6. Break Lab: open a break, reverse one slice, Save New, To Pattern, play it.
7. Play a song through several pattern changes with a long streamed sample in it.
8. Play a stereo sample from a pad and, if you have it connected, from a MIDI keyboard.
9. Sample Editor: one of the vintage samplers, then Convolution Reverb with a short WAV.
10. Save an instrument as .pti and load it into another slot.

## After approval
1. One run of "Build Tracker CE Firmware" on `release/1.22.0` with `release_version` = `1.22.0`. It publishes nothing.
2. Jamie tests exactly that file.
3. With his separate approval: `main` to the release commit, then "Publish Twisted Release".
