# Release plan: Phase 2 stable release from `fc60c05` (24 Dec 2026)

**Plan only.** No merge, build, tag or release has been made. Each step in section 9 needs Jamie's approval.

## 1. Read this first: a push to `main` publishes

`build.yml` publishes a release on **every push to `main`** that is not `[skip ci]`, and on every `v*` tag. The version comes from `version.mk`, with `overwrite_files: true` and `make_latest: true`.
**`fc60c05` still says 1.20.1.** Pushing it to `main` as it is would replace the published v1.20.1 files, which are the recovery firmware. That has already
happened once with identical sources (TWP-016). So, in this order: keep a separate recovery copy, change the version, change the publishing rule, then merge.

## 2. Version

**v1.21.0** for all three devices in `version.mk`, as before. New features, so a minor version. Only the Tracker+ image is tested.

## 3. Integration

`main` (`1dff845`) is a direct ancestor of `fc60c05`: 124 commits ahead, 0 behind. No merge conflicts are possible and no code needs choosing.

1. Branch `release/1.21.0` from exactly `fc60c05`.
2. Add only: `version.mk`, `CHANGELOG.md`, the manual and release text, the publishing rule in `build.yml`, and the documents from `feature/phase2-candidate`.
3. Build it by hand, verify it (section 4), and Jamie checks that file (section 8).
4. Fast-forward `main` to the same commit, so the source on `main` is the source that was tested.
5. Tag that commit `v1.21.0`, which publishes.

**Publishing rule to change in step 2:** publish from tags only, never from a push to `main`, and refuse if that release already exists.
The commit must not say `[skip ci]`, or the tag would not build either.
`feature/phase2-candidate` is not merged as a branch: only its documents are taken. Its commits carry AI co-author lines, which the pull-request check refuses, so `main` is updated by push, as before.

## 4. Proving the release is `fc60c05`

| Check | Must show |
|---|---|
| `git diff fc60c05 <release commit>` | Only the files in section 3, step 2. No file under `core/`, `synth/`, `platforms/` or `util/` |
| Image compared with the accepted `TrackerPlus_CE_fc60c05.ptf` (`aa91005e…`) | Differences only where the version and build number are stored. Each one listed and explained |
| ITC, DTC, OC, external RAM, heap, stack size, `SAMPLE_MEMORY_SIZE` | As `fc60c05`; flash may move by a few bytes |
| Mandatory tests, ARM comparison, start-up audit `--strict`, image checks | All pass |
| Published file | The same SHA-256 as the file Jamie checked |

The image cannot be byte-identical to `fc60c05`, because it holds its version and its commit number (`BUILD_ID`). Two builds of the **same** commit should be identical; the
last row proves it. If it fails, the release is withdrawn, not explained away.

**Stack exception:** the deepest chain of direct calls is 7,272 B, over the 6,144 B check. ChatGPT accepted this for the candidate. The limit stays at 6,144 B. The release check passes only if the figure is
**at most 7,272 B and the source is `fc60c05`'s**. Most ever measured: 9,549 of 20,480 B.

## 5. Package

| Item | Note |
|---|---|
| `TrackerPlus_Twisted_1.21.0.ptf` | Production. The diagnostic image is never published |
| CRAFTY library, 10 banks, 512 presets | **The current release step does not include it.** Without it the Library is empty, so it must be added |
| Manual (PDF) | **Out of date:** it has no SUB2, Library or Mutate, and the release text describes only Song Mode. To be written before release |
| `Twisted_Symbols.zip`, effects | As before |
| `SHA256SUMS.txt` | New |
| Original Tracker and Mini builds | Published before as untested. **Jamie to choose:** keep, or leave out |

## 6. Release notes (draft)

**New**
- SUB2 synth with 128 presets. SUB is unchanged.
- CRAFTY Library with 512 presets, your own presets, and Mutate (0–100 %).
- CRAFTY Library presets keep their wavetable files.
- NOTE + screen buttons change octave and root key in the Pattern Editor.

**Fixed**
- Crashes when choosing synth instruments, seen in testing (TWP-067). **v1.20.1 still has this fault.**
- CRAFTY: Mutate percentage, "damaged preset" on Save As, Save As label.

**Performance:** faster synth code. No percentage is claimed, because the benchmarks were not run.

**Known limits**
- **MIDI clock in and out is untested in this release.** The owner waived the test on 24 December 2026.
- Tested on the Tracker+ only.
- Heavy card or screen work (saving, Mutate, loading) can hold up reading for about a second. A long sample streamed from the card could then drop out. It did not in testing (TWP-077).
- Loading a synth patch while playing may click (TWP-068).
- While wavetable folders are re-read, a file can briefly show as missing (TWP-078, also in v1.20.1).
- If the card is full, the wavetable list can be saved damaged, and a project may then play the wrong wavetable (TWP-079, also in v1.20.1).
- A missing wavetable file is handled in computer tests; not tried on the Tracker.

## 7. Backup, downgrade and recovery

**Before installing**
1. Save the project. Switch off. Put the card in the computer.
2. Copy the **whole card** to a dated folder. It includes `/Projects`, `/Crafty/TableIndex.txt` and `/Crafty/Banks/User`.
3. Keep `TableIndex.txt` with its projects: saved wavetable choices are numbers that point into it.

**My Presets**

| Firmware | `My Presets.crbank` version 1 | Version 2 (made by the first preset with a wavetable file) |
|---|---|---|
| v1.21.0 | Reads; becomes version 2 when needed | Reads and writes |
| `f92b542`, `9254890` (test builds) | Reads and writes | Refuses the **whole bank**; does not damage it |
| v1.20.1 | No Library: ignored | Ignored |

**Going back to v1.20.1:** copy the card first, then install v1.20.1. The project format has not changed. **v1.20.1 does not have SUB2. What it does with a project
that uses SUB2 is not tested,** so use the project from the backup, or change those parts to another synth first. To return, install v1.21.0 again: the banks are still there.

**Recovery firmware:** `TrackerPlus_Twisted_1.20.1.ptf`, 6,515,009 B, SHA-256 `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da`. GitHub's own record of the published file showed this hash on 24 Dec.
It has been used on the Tracker+ through the reset button (3 Dec).
1. Switch off and unplug. On the card, `/Firmware` must hold **only** this file. A second card kept ready is best.
2. Card in, power on, press the recessed reset button.

**Still missing:** the protected copy, tag `recovery/v1.20.1` on `1dff845` (TWP-016). Claude cannot push tags. After v1.21.0, v1.20.1 stays the recovery image, because it is the only one proven through the reset button; it does contain TWP-067.

## 8. Last check on the Tracker (about 10 minutes, the release file only)

1. Copy the file, check its SHA-256, install. Config shows **1.21.0**.
2. Open a normal project. Play for 3 minutes with samples, SUB2 and CRAFTY.
3. Library: load one factory preset, and one of your own that uses a wavetable.
4. Save the project. Switch off and on. It opens and sounds the same.

This checks the new image, not the features. Nothing accepted earlier is repeated.

## 9. What Jamie approves, in order

| # | Approval | Result |
|---|---|---|
| A | Create the `recovery/v1.20.1` tag and release (Jamie does this on GitHub) | Recovery files safe |
| B | Version 1.21.0, and whether to include the Original and Mini builds | |
| C | Create `release/1.21.0` with the changes in section 3, step 2 | No build |
| D | One CI run of that branch (the last took 37 minutes) | Release file for ChatGPT's review |
| E | Jamie's check (section 8), then the merge to `main` | CI runs again; nothing published |
| F | Tag `v1.21.0` | Published. If the hash differs, withdrawn |

**Stop if:** any file outside section 3 differs, any check fails, or the published hash differs from the tested file.
