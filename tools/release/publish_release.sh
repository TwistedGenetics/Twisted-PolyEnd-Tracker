#!/usr/bin/env bash
# Twisted release: publishes checked release files. Used by publish-release.yml; compiles nothing.
#   publish_release.sh <folder> <version> <approved commit> <run id> <SHA-256 of the firmware that the owner tested> [evidence]
# Order: draft, read back, compare, make the tag, check that the tag is on the approved commit, only then make it public.
# Any mismatch stops it with the release still a draft.
set -euo pipefail
D="$1"; VER="$2"; COMMIT="$3"; RUN="$4"; SHA="$5"; EV="${6:-}"; TAG="v$VER"
HERE=$(cd "$(dirname "$0")" && pwd)
fail() { echo "::error::$*"; exit 1; }
[[ "$COMMIT" =~ ^[0-9a-f]{40}$ ]] || fail "the approved commit must be 40 characters, 0-9 and a-f"
tag_ok() { # the tag as GitHub has it: directly on the approved commit
  local at; at=$(gh api "repos/$GH_REPO/git/ref/tags/$TAG" --jq '.ref + " " + .object.type + " " + .object.sha') || return 1
  echo "tag: $at"
  [[ "$at" == "refs/tags/$TAG commit $COMMIT" ]]
}

bash "$HERE/verify_release_files.sh" "$D" "$VER" "$COMMIT" "$RUN" "$SHA" "$EV"
NOTES=$(mktemp); cp "$D/RELEASE_NOTES.md" "$NOTES"
[[ -z "$EV" ]] || printf '\n**Checks:** four checks in `TEST_RESULTS.txt` could not run during the build. They passed afterwards on the same files: see `VERIFICATION_RESULTS.txt`.\n' >> "$NOTES"
gh release create "$TAG" "$D"/* ${EV:+"$EV"} --draft --target "$COMMIT" --title "Twisted Tracker $TAG" --notes-file "$NOTES"
BACK=$(mktemp -d)
gh release download "$TAG" -D "$BACK"
if [[ -n "$EV" ]]; then # published beside the original files, which stay as they were
  cmp "$EV" "$BACK/VERIFICATION_RESULTS.txt" || fail "the uploaded evidence differs; the release stays a draft"
  rm "$BACK/VERIFICATION_RESULTS.txt"
fi
diff -r "$D" "$BACK" || fail "the uploaded files differ; the release stays a draft"
bash "$HERE/verify_release_files.sh" "$BACK" "$VER" "$COMMIT" "$RUN" "$SHA" "$EV"

# GitHub refuses this if the tag exists already
gh api -X POST "repos/$GH_REPO/git/refs" -f ref="refs/tags/$TAG" -f sha="$COMMIT" > /dev/null || fail "the tag $TAG could not be made; the release stays a draft"
tag_ok || fail "the tag $TAG is not on the approved commit $COMMIT; the release stays a draft"
STATE=$(gh release view "$TAG" --json tagName,targetCommitish,isDraft --jq '.tagName + " " + .targetCommitish + " " + (.isDraft | tostring)')
[[ "$STATE" == "$TAG $COMMIT true" ]] || fail "the draft is not for $TAG on $COMMIT: $STATE; it stays a draft"

gh release edit "$TAG" --draft=false --latest --verify-tag
tag_ok || { gh release edit "$TAG" --draft=true; fail "the tag moved while publishing; the release is a draft again"; }
echo "published $TAG on $COMMIT"
