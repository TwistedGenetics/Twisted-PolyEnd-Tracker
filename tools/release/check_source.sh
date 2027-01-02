#!/usr/bin/env bash
# Twisted release: the firmware source must be that of the accepted candidate; only the version may differ.
# Run from the repository root; --after-build leaves out the check for changed files, as a build writes some.
set -euo pipefail
ACCEPTED=a573ab7c659fdaa0b1b77c9938dffe23f5d5beec   # 1.26.0: 1.25.0 with freeze, ducking, mixer snapshots, scenes, 64 slices, morph, section export, Master EQ in exports (docs/tasks/release-1.26.0.md)
fail() { echo "::error::$*"; exit 1; }
git cat-file -e "$ACCEPTED^{commit}" 2>/dev/null || fail "the accepted commit $ACCEPTED is not here (fetch the whole history)"
git merge-base --is-ancestor "$ACCEPTED" HEAD || fail "this commit does not follow from the accepted ${ACCEPTED:0:7}"
[[ "${1:-}" == --after-build ]] || { git diff --quiet && git diff --cached --quiet; } || fail "the working tree has changes that are not committed"
# Everything that differs must be on this list: documents, workflows, release tools and the version number
OTHER=$(git diff --name-only "$ACCEPTED" HEAD | grep -vE '^(docs/|tools/release/|\.github/workflows/(build|publish-release)\.yml$|(README|CHANGELOG|CLAUDE|STATUS|TWISTED_SONG_MODE)\.md$|version\.mk$)' || true)
[[ -z "$OTHER" ]] || fail "files outside the release list differ from ${ACCEPTED:0:7}: $OTHER"
# version.mk: only the numbers of the version may differ
VDIFF=$(diff <(git show "$ACCEPTED:version.mk") version.mk | grep '^[<>]' | grep -vE '^[<>] (ORIGINAL|PLUS|MINI)_VER_(MAJOR|MINOR|PATCH) *:= [0-9]+$' || true)
[[ -z "$VDIFF" ]] || fail "version.mk differs in more than the version: $VDIFF"
echo "firmware source: identical to ${ACCEPTED:0:7} (core, synth, platforms, util, build files); version.mk: numbers only"
