#!/usr/bin/env bash
# Twisted release: the four checks left open for the saved v1.21.0 build, on the files of that run. Compiles nothing and
# changes nothing in the original run or its artifacts: it only downloads them. For this one build only, all pinned here.
set -uo pipefail
VER=1.21.0
RUN=51785418784
COMMIT=ca2a076d8179e258837d8ac1ef4fc046ba3cbe40
FW_SHA=094d6fb1455d31e3d2564aa3704c88b9dec2a7310d3f98c825df7ad367698d73
AXF_SHA=798ead6de5a0f41990fec4e91e60e221006f68425a1e57215fd77935e55d5e1b      # from hashes.txt in that run's log
ARTIFACT=17849571680
ARTIFACT_SHA=7ff19f113e3a4b792c4ef0357a12232517c049f1c6d129b59086fce444693fed  # the zip, as printed when it was uploaded
FAILED_STEP="Release files - collect, check and hash (Tracker+)"
T=tools/release; TC="${TW_TOOLCHAIN:-$PWD/agt/10.3/bin/arm-none-eabi-}"
WORK=$(mktemp -d); OUT=build/Verification; REP=$OUT/VERIFICATION_RESULTS.txt; FAILED=()
source "$T/accepted_1.21.0.sh"
rm -rf "$OUT"; mkdir -p "$OUT"
check() { # name command...
  local name="$1"; shift
  { echo; echo "== $name"; } >> "$REP"
  if "$@" >> "$REP" 2>&1; then echo "PASS: $name" >> "$REP"; else echo "FAIL: $name" >> "$REP"; FAILED+=("$name"); fi
}
FW=TrackerPlus_Twisted_$VER.ptf
cat > "$REP" <<INFO
Twisted Tracker $VER: verification of the saved build. No firmware was compiled in this run.
version: $VER
firmware: $FW
firmware_sha256: $FW_SHA
commit: $COMMIT
run: $RUN
artifact: $ARTIFACT
artifact_sha256: $ARTIFACT_SHA
accepted_source: $ACCEPTED
accepted_run: $ACCEPTED_RUN
verification_run: ${GITHUB_RUN_ID:-local}
verification_commit: $(git rev-parse HEAD)
INFO

original_run() {
  local r; r=$(gh api "repos/$GITHUB_REPOSITORY/actions/runs/$RUN" --jq '[.head_sha, .event, .head_branch, .run_attempt] | join(" ")'); echo "$r"
  [[ "$r" == "$COMMIT workflow_dispatch release/$VER 1" ]] || return 1
  r=$(gh api "repos/$GITHUB_REPOSITORY/actions/runs/$RUN/jobs" --jq '.jobs[].steps[] | select(.conclusion != "success" and .conclusion != "skipped") | .name'); echo "failed steps: $r"
  [[ "$r" == "$FAILED_STEP" ]]
}
artifact_same() {
  local r; r=$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$ARTIFACT" --jq '[.name, .digest, .workflow_run.id, .expired] | join(" ")'); echo "$r"
  [[ "$r" == "twisted-release-$VER sha256:$ARTIFACT_SHA $RUN false" ]]
}
get_saved() { # the release files as they were saved, each against the original SHA256SUMS.txt; image and map of the same build
  gh run download "$RUN" -R "$GITHUB_REPOSITORY" -n "twisted-release-$VER" -D "$WORK/release" &&
  gh run download "$RUN" -R "$GITHUB_REPOSITORY" -n engineering-reports -D "$WORK/newrep" &&
  ( cd "$WORK/release" && sha256sum --strict -c SHA256SUMS.txt ) &&
  echo "firmware: $(sha "$WORK/release/$FW")" && [[ "$(sha "$WORK/release/$FW")" == "$FW_SHA" ]] &&
  grep -qxF "commit: $COMMIT" "$WORK/release/BUILD_INFO.txt" && grep -qxF "run: $RUN" "$WORK/release/BUILD_INFO.txt" &&
  unzip -q "$WORK/release/Twisted_Symbols.zip" -d "$WORK/sym" &&
  cp "$(one "$WORK/sym" "TrackerPlus_${VER}_${COMMIT:0:7}.axf")" "$WORK/new.axf" &&
  cp "$(one "$WORK/newrep" TrackerPlus.map)" "$WORK/new.map" &&
  echo "image (.axf): $(sha "$WORK/new.axf")" && [[ "$(sha "$WORK/new.axf")" == "$AXF_SHA" ]]
}
only_these_failed() { # the original results: exactly the four checks that had nothing to compare with
  local r; r=$(grep '^FAILED: ' "$WORK/release/TEST_RESULTS.txt"); sed 's/^/  original run: /' <<< "$r"
  [[ "$r" == "FAILED: accepted images of run $ACCEPTED_RUN
FAILED: same RAM use as the accepted image (other differences listed)
FAILED: fast RAM (ITC): same size, no new call into flash
FAILED: stack of the CRAFTY library code" && $(grep -c '^PASS: ' "$WORK/release/TEST_RESULTS.txt") == 9 ]]
}
same_image() { # the image that is checked is the one inside the firmware file: every byte, and nothing else but padding
  "${TC}objcopy" -O ihex "$WORK/$1.axf" "$WORK/$1.hex" && python3 -I -c '
import sys; sys.path.insert(0, sys.argv[1]); import image_compare as i
a, b = i.hexfile(sys.argv[2]), i.hexfile(sys.argv[3])
wrong = sum(b.get(k) != v for k, v in a.items()); rest = [v for k, v in b.items() if k not in a]
print(f"{len(a)} bytes of the image, {wrong} missing or different in the firmware file; {len(rest)} padding bytes, {sum(v != 255 for v in rest)} not FF")
sys.exit(bool(wrong or any(v != 255 for v in rest)))' "$T" "$WORK/$1.hex" "$2"
}

check "original run: its commit, and only the release-file step failed" original_run
check "original artifact unchanged" artifact_same
check "saved files: all hashes, firmware, commit, run, image" get_saved
check "original results: only the four outstanding checks failed" only_these_failed
check "image and firmware file belong together (new)" same_image new "$WORK/release/$FW"
check "OUTSTANDING 1: accepted firmware ${ACCEPTED:0:7}, full SHA-256" get_accepted
check "image and firmware file belong together (accepted)" same_image accepted "$WORK/accepted.ptf"
check "OUTSTANDING 2: RAM layout as the accepted image" python3 -I "$T/image_compare.py" "$WORK/accepted.axf" "$WORK/new.axf" "$WORK/accepted.ptf" "$WORK/release/$FW" "$TC"
check "OUTSTANDING 3: fast RAM (ITC): same size, no new call into flash" python3 -I "$T/itc_compare.py" "$WORK/accepted.axf" "$WORK/new.axf" "$TC" tools/perf
check "OUTSTANDING 4: stack of the CRAFTY library code" stack_ok "$WORK/new.axf"
{ echo; [[ ${#FAILED[@]} == 0 ]] && echo "ALL OUTSTANDING CHECKS PASSED for $FW_SHA" || printf 'FAILED: %s\n' "${FAILED[@]}"; } >> "$REP"
( cd "$OUT" && sha256sum VERIFICATION_RESULTS.txt > VERIFICATION_RESULTS.sha256 )
{ echo '```text'; grep -E '^(firmware_sha256|commit|run|PASS|FAIL|ALL)' "$REP"; echo '```'; } >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
cat "$REP" "$OUT/VERIFICATION_RESULTS.sha256"
[[ ${#FAILED[@]} == 0 ]]
