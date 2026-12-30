# Release 1.22.0: package for independent review (30 Dec 2026)

**PUBLISHED 30 Dec 2026: https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker/releases/tag/v1.22.0** (`main` and tag at `33a6eb68`; run 52861236382 published the files of build run 52828914988 without another build; firmware SHA-256 on the release page `bcb699c519eddc132ac7caab7580414b4e29ebbf9425883f42c7010bcdfcd810`, the file Jamie tested).

## Hardware acceptance, Jamie, Tracker+, 30 Dec 2026
**10 PASS, 0 FAIL, 0 outstanding** (all ten steps below, build `33a6eb68`). ChatGPT recommended publication, Jamie authorised it (23:21). This also closes the checks left open from v1.21.0. **External MIDI clock: untested.** No log file was sent, so there are no new CPU figures.

## Third build, 30 Dec: run 52828914988, `33a6eb68`
| Step | Result |
|---|---|
| Three models, start-up gate | Passed |
| Mandatory tests | **33 of 33** |
| Release checks | **14 of 14** |
| Firmware | `TrackerPlus_Twisted_1.22.0.ptf`, SHA-256 `bcb699c519eddc132ac7caab7580414b4e29ebbf9425883f42c7010bcdfcd810` |
| SD card files | `Twisted_1.22.0_SD_Card.zip`, SHA-256 `b858e5a3277f8bc05fde75bacdbe37c4ee9021ceb46d4fa20e8fb6ed5a19357c` |
| Recovery | `Recovery_Card_v1.20.1.zip`, SHA-256 `c94587845968ff1ad86a8cf04e721a540e0ab6733b4fb3f3d6031dfbd6575332` |

- Package: artifact `twisted-release-1.22.0` of that run, 24.5 MB, kept until 30 March 2027. It can't be downloaded in Claude's session; figures and hashes are from the build's log.
- Compared with v1.21.0's stored image: ITC +576 B, no new call into flash, stack 7,272 B unchanged.
- The files of the two earlier runs are not to be used.

## Second build, 30 Dec: run 52790830383, `1adec0fb`
| Step | Result |
|---|---|
| Three models, start-up gate | Passed |
| Mandatory tests | **33 of 33** |
| Release checks | **13 of 14 passed. Failed: "memory exactly as reviewed"** |
| Files | Complete in the run's artifact `twisted-release-1.22.0`; their TEST_RESULTS.txt says FAILED, so the publishing tool refuses them |
| Firmware | `TrackerPlus_Twisted_1.22.0.ptf`, SHA-256 `2d3611a03ed4635d52d68dc94f0dfa4380fc6b257056499ece5c0b24670bec0e` |

- **What differs:** DTC 356,528 B, expected 356,524 B. ITC, OC and external RAM are as reviewed.
- **Why:** the expected figure came from Claude's local build. GitHub's compiler package (Arm's own) and the local one (xPack) are the same compiler version with separately built C libraries. All 57 symbols of the build log that lie before the C++ library's data have the same address in both images; the 4 bytes come in among the libraries' variables, after 0x20027320. Which variable was not found: the image can't be downloaded here. The first build had 356,528 B too.
- **Correction of this document:** the earlier text explained these 4 bytes as rounding. That was wrong; they are real, and harmless: 3,920 B of DTC are free.
- Passed for the first time on GitHub: comparison with v1.21.0's stored image, no new call into flash, stack 7,272 B, recovery files, contents.

**Decided 30 Dec, 19:59: option 1.** `fix/release-1.22.0-memory-figure` `33a6eb68`, one line on top of `1adec0fb`: the expected DTC is what GitHub builds, 356,528 B. No check is removed or loosened.
1. *Recommended:* review it, move `release/1.22.0` there, one more GitHub build. Every other check has now passed on GitHub.
2. Or accept the files of run 52790830383 with this one deviation, as was done for v1.21.0. That needs an exception in the publishing tools.

## The build of 30 Dec: run 52766923991, `6b2435d5`
- **Failed: 1 of 33 mandatory tests**, "presets, second samples and .pti files on a card that fails". Its test program did not compile: line 237 of `tools/fx/test_card_files.cpp` is refused by g++ 11 (GitHub) and accepted by g++ 13 (used here). The firmware is not concerned: all three models compiled, the start-up gate passed, 32 tests passed, among them the engines on the emulated processor.
- The packaging and its checks were skipped, so they have **not** run on GitHub. No release files exist.
- Memory on GitHub: ITC 128,392 B as reviewed; DTC 356,528 B, 4 B more than reviewed. This was overlooked here.
- **Cause: Claude tested the test programs only with the newer compiler.** From now on the whole suite is run with g++ 11 before a build is proposed.

## Correction, for review: `fix/release-1.22.0-test-compiler` `1adec0fb`
`release/1.22.0` was moved to it on 30 Dec, 16:22, with Jamie's approval. Two commits on top of it; `core`, `synth`, `platforms`, `util`, version and workflows are unchanged:
1. The line in the test program.
2. `check_source.sh` accepts that one file with exactly this content (it would have refused the correction), with two tests that nothing else gets through.

Checked here with g++ 11: 33 of 33 mandatory tests; the release tools' own tests; the packaging step on a local build. In that step only the three checks that need v1.21.0's stored image could not run (its download is blocked here). The local file is not for flashing: only a GitHub build is released.

## The 8 bytes in the ITC figures: explained, no difference in memory
ITC starts at address 8, not 0: the first 8 bytes are left free by the linker script. The linker counts from there, **128,392 B** (this document). `memory_check.py` counts from address 0, **128,400 B**. Both mean the same image, ending at address 128,400. (The 4 B in DTC are something else: see the second build.) The checker is to count as the linker does from the next release on; it is not changed now, to leave the reviewed release tools alone.

## The release
- Branch **`release/1.22.0`** `1adec0fb`, firmware source **`b8b385e7`** unchanged (`core`, `synth`, `platforms`, `util`, build files). On top: version number, texts, manual, release checks.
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
1. Done: the build (third run above).
2. Jamie tests exactly that file.
3. With his separate approval: `main` to the release commit, then "Publish Twisted Release".
