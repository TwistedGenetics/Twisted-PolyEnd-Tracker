#!/usr/bin/env bash
# Twisted release: checks downloaded release files before (and again after) they are published.
#   verify_release_files.sh <folder> <version> <commit> <run id> <SHA-256 of the firmware that the owner tested> [evidence]
# [evidence]: only for the one build named in exception_1.21.0.sh. Every other release must have passed all its checks.
set -euo pipefail
D="$1"; VER="$2"; COMMIT="$3"; RUN="$4"; SHA="$5"
fail() { echo "::error::$*"; exit 1; }
FW="TrackerPlus_Twisted_${VER}.ptf"
[[ "$SHA" =~ ^[0-9a-f]{64}$ ]] || fail "the firmware SHA-256 must be 64 characters, 0-9 and a-f"
( cd "$D" && sha256sum --strict --quiet -c SHA256SUMS.txt ) || fail "a file does not match SHA256SUMS.txt"
LISTED=$(sed -E 's/^[0-9a-f]{64} [ *]//' "$D/SHA256SUMS.txt" | LC_ALL=C sort)
HAVE=$(cd "$D" && ls -A | grep -vxF SHA256SUMS.txt | LC_ALL=C sort)
[[ "$LISTED" == "$HAVE" ]] || fail "files not in SHA256SUMS.txt, or missing: $HAVE"
[[ "$(sha256sum "$D/$FW" | cut -d' ' -f1)" == "$SHA" ]] || fail "$FW is not the file that was tested ($SHA)"
for L in "version: $VER" "commit: $COMMIT" "run: $RUN" "firmware_sha256: $SHA"; do
  grep -qxF "$L" "$D/BUILD_INFO.txt" || fail "BUILD_INFO.txt does not say '$L'"
done
grep -qxF "ALL RELEASE CHECKS PASSED" "$D/TEST_RESULTS.txt" \
  || { [[ -n "${6:-}" ]] && bash "$(dirname "$0")/exception_1.21.0.sh" "$D" "$VER" "$COMMIT" "$RUN" "$SHA" "$6"; } \
  || fail "the release checks did not all pass"
echo "release files: complete, unchanged since run $RUN, firmware $SHA"
