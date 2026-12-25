# v1.21.0 release checkpoint, for ChatGPT's review (25 Dec 2026)

**Stopped before CI.** Nothing has been built, merged, tagged or published. Task: TASK.md, "Final Phase 2 Release Preparation".

## 0. Corrections after ChatGPT's review of `292823a` (25 Dec)
ChatGPT accepted the firmware source, and the packaging and single-build publishing subject to two corrections. Both are in **`ca2a076d8179e258837d8ac1ef4fc046ba3cbe40`**: 4 files in `tools/release/` and `publish-release.yml`; no firmware, document or build-workflow change.
1. **Full hash of the accepted firmware.** The release run now requires all 64 characters: `aa91005ea9e2d64cac7b7d10d2c47ff7c639d06b58ff078f96c06b0b139263ee`. Taken from the log of run 51398627006 and the same as in phase2-crafty-review-2026-12-23.md.
2. **Tag checked before the release is public.** New `tools/release/publish_release.sh`: draft, read back, compare, make the tag, read the tag back from GitHub, and publish only if it is directly on the approved commit. An existing, unreadable or mismatched tag, or a draft for another target, leaves the release a draft. The tag is read once more afterwards; if it moved in between, the release goes back to draft.
   Also added: the full approved commit is typed in when publishing, and must be the commit that the run built.

All earlier checks stay. The tools' own tests are now 28 cases (10 new ones for publishing, against a stand-in for GitHub's tool): 28 of 28 as expected. The real publishing step has still never run on GitHub.

## 1. Proposed release commit
**`ca2a076d8179e258837d8ac1ef4fc046ba3cbe40`**, branch `release/1.21.0`: two commits on top of the accepted `fc60c05e7713549b2921ec8c54d7267468e22396`. `main` (`1dff845`) is its ancestor, so `main` can be fast-forwarded to it without a merge commit.

## 2. Changes relative to `fc60c05`
31 files. **Nothing in `core/`, `synth/`, `platforms/`, `util/`, the Makefiles or the preset banks.** Sound, sample memory, heap, memory map, 720 MHz clock and project format are therefore the accepted source.

| Files | Change |
|---|---|
| `version.mk` | 1.20.1 to 1.21.0, numbers only. The only change that reaches the firmware, with the build number |
| `.github/workflows/build.yml`, `publish-release.yml` (new) | Section 4 |
| `tools/release/` (new) | Release checks and packaging. `check_image.py`, `itc_compare.py` and `stack_compare.py` are the ones used for the `fc60c05` package, unchanged |
| `docs/manual/`, manual PDF | Version 4.0, 35 pages: SUB2, CRAFTY Library, My Presets, Mutate, NOTE shortcuts, backup, recovery, limits |
| `docs/release/` (new) | Release notes; install and recovery guide |
| README, CHANGELOG, TWISTED_SONG_MODE, CLAUDE, STATUS, `docs/tasks/` | Records and publishing rules |

`tools/release/check_source.sh` enforces this list in the release run: any other changed file stops the run before the build.

**Not byte-identical to the accepted file, and it can't be:** the version and the 7-character build number are inside the image. The release run compares it with the accepted image: RAM use must be the same; flash, symbol and byte differences are listed for review.

## 3. Recovery protection
| Check | Result |
|---|---|
| The six published v1.20.1 firmware and symbol/manual/effects files against GitHub's own SHA-256 | All match |
| Tracker+ file | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da`, 6,515,009 bytes: the recorded recovery file |
| Second copy | Branch `recovery-files/v1.20.1`, commit `2258276e96dad132cdfd6739376853384f206c6d`: 3 firmware files, symbols, SHA256SUMS. Read back from GitHub: matches |
| Tag `recovery/v1.20.1` | **Not made.** GitHub refuses tags from Claude (HTTP 403). Optional: Jamie can make it on GitHub. A branch can be moved or deleted, so the release also carries `Recovery_Card_v1.20.1.zip`, taken from that exact commit and checked by hash |

v1.20.1 is the recovery version because recovery with it is proven on the hardware. It still has the TWP-067 fault, and the guide says so.

## 4. Release workflow (TWP-016)
**Before:** every push to `main` without `[skip ci]`, and every `v*` tag, built and published, replacing files of the same version.

**Now:**
1. A push or tag starts no build and publishes nothing. The build workflow has no write access to releases.
2. A release build is one manual run with `release_version`. It is refused on any branch but `release/<version>`, with any other option, with another number in `version.mk`, or if the tag or release exists.
3. `publish-release.yml`, by hand and only on `main`, publishes a finished run's files. It compiles nothing and refuses an existing tag, release or draft.

**Left over:** older commits still contain the old workflow. Until `main` moves, a push to `main` that isn't based on this branch would still publish. Afterwards, a `v*` tag put on an old commit still would. Neither is part of this plan.

## 5. The tested file is the published file
- The run saves the release files as one artifact, `twisted-release-1.21.0` (kept 90 days), with SHA-256 for each.
- Jamie tests the firmware from that artifact.
- Publishing takes the run number and the SHA-256 of the tested firmware. It downloads that artifact, checks every hash, the commit and the run number, uploads a draft, downloads it again, compares it byte for byte, checks the tag, and only then publishes.
- So there is no second build. **If the hash differs in one character, publishing stops.**

## 6. Checked without a build
| Check | Result |
|---|---|
| Source check on the release commit | PASS |
| Release tools (first 18 cases), good files accepted; changed firmware, rewritten sums, wrong run, extra or missing file, failed check, and changed synth, project format, linker, bank or version files refused | 18 of 18 as expected |
| Packaging rehearsal with v1.20.1 files standing in for the new build | All 11 files made; contents, presets (512), SUB2 (128), recovery hash and documents PASS |
| Same rehearsal: build number, crash recorder, accepted image, ITC, stack | Fail, as they must: the stand-in is not this build, and has no map file |

**Not tested, because it needs GitHub:** both workflows have never run. In particular, fetching the accepted `fc60c05` files inside the run, and the publishing steps. The accepted run's files exist until 23 Mar 2027. If a packaging check fails, the firmware is still saved for review, but publishing refuses that run; a new build would then need Jamie's approval.

## 7. Known limitations (all in the release notes or manual)
- **MIDI clock in and out: untested, waived by Jamie.** Tracker+ only; no Original or Mini files.
- Saving, Mutate or loading can hold the card for about a second: a long streamed sample could drop out (TWP-077; it did not in testing).
- Wavetable files can briefly look missing during a re-scan (TWP-078); a damaged index can swap wavetables (TWP-079). Both are also in v1.20.1.
- A synth patch loaded during playback may click. No performance figure is claimed.
- v1.20.1 has no SUB2; what it does with a SUB2 project is untested.
- Stack: 7,272 B, accepted for this source only. The run fails above that; the 6,144 B limit is unchanged.

## 8. After approval
1. Claude starts "Build Tracker CE Firmware" once on `release/1.21.0` with `release_version` = `1.21.0`, and checks that the built commit is `ca2a076`.
2. Claude reports the download link, build number, SHA-256 and test results. The link opens GitHub's page for the run; Jamie must be signed in.
3. Jamie's check, 8 steps, not repeating earlier tests:
   1. Install; Config > Firmware shows 1.21.0.
   2. Play an existing busy project for 3 minutes.
   3. CRAFTY and SUB2 play.
   4. Load a CRAFTY factory preset.
   5. Load a saved CRAFTY preset that uses an external wavetable.
   6. Browse wavetable presets during playback; listen for glitches.
   7. Edit > Save As, then reload that patch.
   8. Save the project, restart, and check the sounds come back.
4. With Jamie's separate approval: `main` is fast-forwarded to the release commit, then "Publish Twisted Release" is run.

## Decision asked for
- **Jamie:** may Claude start the one v1.21.0 release build from `ca2a076`?
