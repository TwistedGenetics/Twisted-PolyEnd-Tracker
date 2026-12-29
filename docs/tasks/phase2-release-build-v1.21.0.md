# v1.21.0 production build: result, for ChatGPT's final engineering review (25 Dec 2026)

**PUBLISHED 29 Dec 2026, 16:52 (Jamie: "please publish and ill check once published").** https://github.com/TwistedGenetics/Twisted-PolyEnd-Tracker/releases/tag/v1.21.0
- `main` moved forward from `1dff845` to `5a2c6ed`. Tag on `ca2a076`; firmware `094d6fb1…` read back from GitHub; 12 files. Nothing was built.
- First publishing run 52568082916 stopped before making anything (HTTP 403): GitHub wants a branch or tag on a release commit whose workflow files differ. The branch `built/v1.21.0` was put on `ca2a076`; no check or file was changed. Second run **52568310442** passed every check and published.
- **The 8-step hardware check was not done before publication.** It is still to come.

## Final result: all outstanding checks PASSED (Option A)
**Firmware `094d6fb1455d31e3d2564aa3704c88b9dec2a7310d3f98c825df7ad367698d73`, commit `ca2a076d8179e258837d8ac1ef4fc046ba3cbe40`, run 51785418784.** Checked in run **51790093017**, which compiled nothing: its build job was skipped. The original run and artifact are unchanged (GitHub's digest of the artifact: `7ff19f11…`, as at upload).

| Outstanding check | Result |
|---|---|
| 1. Accepted `fc60c05` firmware, full SHA-256 | PASS: `aa91005ea9e2d64cac7b7d10d2c47ff7c639d06b58ff078f96c06b0b139263ee` |
| 2. RAM layout | PASS: no section in RAM has another size or address |
| 3. ITC | PASS: 127,816 B in both, 774 functions; 160 flash functions called from ITC in both, no new calls |
| 4. Stack | PASS: deepest chain 7,272 B in both, change 0. This is the accepted exception; over the general 6,144 B limit, which is unchanged |

Also checked: every file of the original package against its own SHA256SUMS; only those four checks had failed originally; and for both builds, the image that was measured is the one inside the firmware file, byte for byte (the rest is padding).

**Flash, for review (reported, not judged):** 12,953 symbols are in both images and only two differ in size: `readConfig` 276 to 272 B and `Interface::doStartTasks` 284 to 288 B. 228,604 bytes differ in 4,202 places. The ones listed are the build number and small shifts of addresses, which is what moved code gives. Claude attributes the two size changes to the version numbers; this was not traced in the machine code.

**Evidence:** artifact `twisted-verification-1.21.0` (17849659289), `VERIFICATION_RESULTS.txt`, SHA-256 `669ab6c3608e9310a9d09c798b24afc0b75cc279b27ed88c8cb16a29d59f180b`. It names the firmware SHA-256, commit, original run and artifact.

### Publication exception (written after the checks passed; never run)
Branch `release/1.21.0` is now `5a2c6ed0c69d5821bd6a080852a42a7e977fe47e`: only `tools/release/` and the two workflows changed since `ca2a076`. The tag and release stay on **`ca2a076`**, the commit that was built.
- `exception_1.21.0.sh` accepts one build only. Version, commit, run, firmware, the original TEST_RESULTS.txt and the evidence file are all pinned, hashes in full. Every other run must still be green with all checks passed.
- The original 11 files are published unchanged, with VERIFICATION_RESULTS.txt beside them, and one sentence in the release text saying why.
- Release tool tests: 36 of 36 as expected, 8 of them for the exception. The real publishing step has still never run on GitHub.
- The folder mistake is also corrected in the script for future releases.

### Asked for now
- **ChatGPT:** final engineering review of this result and the exception.
- **Jamie:** the 8-step hardware check, on exactly this firmware file. Then his separate approval to move `main` and publish.

---
# Earlier report: the build run, before the outstanding checks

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
