# v1.21.0 production build: result, for ChatGPT's final engineering review (25 Dec 2026)

**The firmware built and passed all 21 mandatory test groups. The run is red: 4 of the 13 release checks did not run properly because of a mistake in Claude's packaging script.** As designed, publishing refuses this run. Nothing is merged, tagged or published. No second build was started.

| | |
|---|---|
| Run | 51785418784, started once with Jamie's approval (12:31) |
| Commit | `ca2a076d8179e258837d8ac1ef4fc046ba3cbe40`, build number `ca2a076` |
| Firmware | `TrackerPlus_Twisted_1.21.0.ptf`, SHA-256 `094d6fb1455d31e3d2564aa3704c88b9dec2a7310d3f98c825df7ad367698d73` |
| SD card zip | SHA-256 `2c1f21fa13c41a2ece4551a609ca79a854eaf81563ef6b7b0b2cbb4198d7c0ce` |
| Release package | Artifact `twisted-release-1.21.0`, 11 files, 23.2 MB, kept until 25 Mar 2027: https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker/actions/runs/51785418784/artifacts/17849571680 (GitHub sign-in needed) |

## Release checks
| Check | Result |
|---|---|
| Source identical to `fc60c05`; version numbers only | PASS |
| Build number in the file; no developer profiling | PASS |
| Production image: crash recorder, fault vectors | PASS |
| 512 CRAFTY presets, 0 faults; 128 SUB2 presets | PASS |
| Recovery firmware v1.20.1, full hash | PASS |
| Documents filled in; release files complete | PASS |
| **Accepted `fc60c05` files fetched, full hash** | **FAIL: script looked in the wrong folder** |
| **RAM use, ITC and stack against the accepted image** (3 checks) | **NOT DONE: nothing to compare with** |

Start-up gate and mandatory tests (21 run, 0 failed) passed before these, in the same run.

## Cause
The accepted package was uploaded with a wildcard path, so its artifact has an extra top folder, `OwnerPackage_fc60c05/`. The script expected `6_SYMBOLS/` at the top. Claude had listed this step as untested in the checkpoint, but had not worked out the folder from the upload path, and the rehearsal's stand-in repeated the same wrong assumption.

## What the two build logs show instead
Both runs print the same engineering reports. Compared line by line, `fc60c05` (run 51398627006) against `ca2a076`:

| Item | Result |
|---|---|
| Linker totals: ITC 127,816 B, DTC 353,032 B, OC 27,268 B, external RAM 67,080,716 B, flash 2,400,260 B | Identical |
| Every section placed in RAM or ITC: size and address | Identical |
| ITC: 774 symbols, 127,532 B | Identical |
| Compiler flags; stack use of the 40 largest functions | Identical |
| Flash code | Two functions changed size by 4 B (`readConfig`, `Interface::doStartTasks`); two pairs of small functions are listed differently. 1,300 or so functions moved by a few bytes. Claude's reading is that this follows from the changed version numbers; it has not been confirmed in the code |

This is good evidence, **not a replacement for the checks**: the calls from ITC into flash and the 7,272 B stack chain were not measured on this image.

## Ways forward (each needs approval)
**A. Recommended: check the saved files, no new build.** Correct the folder in the script, and add a check-only run that compiles nothing. It downloads this exact release package and the accepted files, checks both full hashes, and runs the four checks. Publishing would then require *both* this run's files (hashes as above) and a passed check-only run for the same firmware hash. Every existing rule stays, except that this one red run is accepted when its four checks pass there. The published TEST_RESULTS.txt would be the completed one. The firmware stays the same file.

**B. Correct the script and build again.** Simplest rules, but a second production build with a new build number and hash.

Until this is decided, Jamie's 8-step test should wait: with B it would have to be done on the new file.

## Decisions asked for
- **ChatGPT:** A or B? With A, is the changed publishing rule acceptable?
- **Jamie:** approval of the chosen route before any run is started.
