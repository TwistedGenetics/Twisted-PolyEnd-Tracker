#!/usr/bin/env bash
# Twisted release: collects the release files of the Tracker+ from the build that has just run, checks them and writes
# their SHA-256. Publishes nothing: publish-release.yml publishes exactly these files, without another build.
# Run from the repository root after `make all PLUS_POSTFIX=Twisted_<version>`.
# Every check runs even when one fails; the files stay for the review, and the step fails at the end.
set -uo pipefail
VER="${1:?version}"
ACCEPTED=fc60c05e7713549b2921ec8c54d7267468e22396
ACCEPTED_RUN=51398627006                              # the CI run that built the accepted images
ACCEPTED_SHA=aa91005ea9e2d64cac7b7d10d2c47ff7c639d06b58ff078f96c06b0b139263ee   # the accepted production file, all 64 characters
STACK_ACCEPTED=7272                                   # documented exception for this source only; the limit stays 6144
RECOVERY_COMMIT=2258276e96dad132cdfd6739376853384f206c6d   # branch recovery-files/v1.20.1
RECOVERY_FILE=TrackerPlus_Twisted_1.20.1.ptf
RECOVERY_SHA=3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da
TC="${TW_TOOLCHAIN:-$PWD/agt/10.3/bin/arm-none-eabi-}"
T=tools/release
OUT=build/Release
FW=TrackerPlus_Twisted_${VER}.ptf
AXF=platforms/imx/build-PLUS/TrackerPlus.axf
BANKS=tools/crafty_library/library/Banks
WORK=$(mktemp -d)
REP=$OUT/TEST_RESULTS.txt
FAILED=()
rm -rf "$OUT"; mkdir -p "$OUT"
sha() { sha256sum "$1" | cut -d' ' -f1; }
stop() { echo "::error::$*"; exit 1; }
check() { # name command...
  local name="$1"; shift
  { echo; echo "== $name"; } | tee -a "$REP"
  if "$@" >> "$REP" 2>&1; then echo "PASS: $name" | tee -a "$REP"; else echo "FAIL: $name" | tee -a "$REP"; FAILED+=("$name"); fi
}

[[ -f "build/$FW" ]] || stop "no build/$FW"
[[ -z "${CUSTOM_DEFINES:-}" ]] || stop "built with developer options: $CUSTOM_DEFINES"
COMMIT=$(git rev-parse HEAD); BUILD=$(git rev-parse --short=7 HEAD)
cp "build/$FW" "$OUT/"
FW_SHA=$(sha "$OUT/$FW")
echo "Twisted Tracker $VER, build $BUILD: automated checks (the mandatory tests and the start-up gate ran before this step; the run stops if they fail)" > "$REP"

has_text() { # file text present|absent: the text is in the firmware file's bytes
  python3 -I -c '
import sys; sys.path.insert(0, sys.argv[1]); import image_compare as i
m = i.hexfile(sys.argv[2]); b = bytes(m.get(a, 255) for a in range(min(m), max(m) + 1))
found = sys.argv[3].encode() in b; print(sys.argv[3], "found" if found else "not found"); sys.exit(found != (sys.argv[4] == "present"))' "$T" "$@"
}
banks_ok() { local r; r=$(python3 -I tools/crafty_library/bank_check.py "$1"/*.crbank | tail -1); echo "$r"; [[ "$r" == "10 banks, 512 presets, 0 faults" ]]; }
sub2_ok() { local n; n=$(grep -c '^  { "' core/synth/engines/Sub2Presets.inc); echo "SUB2 presets: $n"; [[ "$n" == 128 ]]; }
get_accepted() {
  gh run download "$ACCEPTED_RUN" -R "$GITHUB_REPOSITORY" -n "owner-package-$ACCEPTED" -D "$WORK/pkg" &&
  gh run download "$ACCEPTED_RUN" -R "$GITHUB_REPOSITORY" -n engineering-reports -D "$WORK/rep" &&
  cp "$WORK/pkg/6_SYMBOLS/TrackerPlus_CE_${ACCEPTED:0:7}.axf" "$WORK/accepted.axf" &&
  cp "$WORK/pkg/1_PRODUCTION_FIRMWARE/TrackerPlus_CE_${ACCEPTED:0:7}.ptf" "$WORK/accepted.ptf" &&
  cp "$(find "$WORK/rep" -name TrackerPlus.map | head -1)" "$WORK/accepted.map" &&
  sha256sum "$WORK/accepted.ptf" && [[ ${#ACCEPTED_SHA} == 64 && "$(sha "$WORK/accepted.ptf")" == "$ACCEPTED_SHA" ]]
}
stack_ok() {
  local r n; r=$(python3 -I "$T/stack_compare.py" "$WORK/accepted.axf" "$AXF" "$TC"); echo "$r"
  n=$(sed -nE 's/^candidate: .*deepest chain ([0-9]+) B$/\1/p' <<< "$r")
  echo "limit 6144 B (unchanged); exception for the source of ${ACCEPTED:0:7}: at most $STACK_ACCEPTED B; here: ${n:-none}"
  [[ -n "$n" && "$n" -le "$STACK_ACCEPTED" ]]
}
recovery_ok() {
  git cat-file -e "$RECOVERY_COMMIT" 2>/dev/null || git fetch -q --depth 1 origin "$RECOVERY_COMMIT" || return 1
  mkdir -p "$WORK/recovery/Firmware"
  git show "$RECOVERY_COMMIT:$RECOVERY_FILE" > "$WORK/recovery/Firmware/$RECOVERY_FILE"
  sha256sum "$WORK/recovery/Firmware/$RECOVERY_FILE"
  [[ "$(sha "$WORK/recovery/Firmware/$RECOVERY_FILE")" == "$RECOVERY_SHA" ]]
}

check "source identical to the accepted ${ACCEPTED:0:7}" bash "$T/check_source.sh" --after-build
check "the file holds this build number ($BUILD)" has_text "$OUT/$FW" "$BUILD" present
check "no developer profiling in the file" has_text "$OUT/$FW" /TwistedPerf.txt absent
check "production image: crash recorder, fault vectors, no profiling" python3 -I "$T/check_image.py" "$TC" "$AXF" production
check "accepted images of run $ACCEPTED_RUN" get_accepted
check "same RAM use as the accepted image (other differences listed)" python3 -I "$T/image_compare.py" "$WORK/accepted.axf" "$AXF" "$WORK/accepted.ptf" "$OUT/$FW" "$TC"
check "fast RAM (ITC): same size, no new call into flash" python3 -I "$T/itc_compare.py" "$WORK/accepted.axf" "$AXF" "$TC" tools/perf
check "stack of the CRAFTY library code" stack_ok
check "CRAFTY library" banks_ok "$BANKS"
check "SUB2 presets" sub2_ok
check "recovery firmware v1.20.1" recovery_ok

fill() { sed -e "s/__VER__/$VER/g" -e "s/__BUILD__/$BUILD/g" -e "s/__FW_SHA__/$FW_SHA/g" "$1"; }
fill docs/release/INSTALL_AND_RECOVERY.html > "$OUT/INSTALL_AND_RECOVERY.html"
fill docs/release/RELEASE_NOTES.md > "$OUT/RELEASE_NOTES.md"

# The files. The SD card zip unpacks straight onto the card.
mkdir -p "$WORK/sd/Firmware" "$WORK/sd/Crafty/Banks/Library"
cp "$OUT/$FW" "$WORK/sd/Firmware/"
cp "$BANKS"/*.crbank "$WORK/sd/Crafty/Banks/Library/"
( cd "$WORK/sd" && zip -q -r -X "$WORK/sd.zip" Firmware Crafty ) && cp "$WORK/sd.zip" "$OUT/Twisted_${VER}_SD_Card.zip"
cp "$OUT/INSTALL_AND_RECOVERY.html" "$WORK/recovery/"
( cd "$WORK/recovery" && zip -q -r -X "$WORK/rec.zip" . ) && cp "$WORK/rec.zip" "$OUT/Recovery_Card_v1.20.1.zip"
mkdir -p "$WORK/sym/symbols" && cp "$AXF" "$WORK/sym/symbols/TrackerPlus_${VER}_${BUILD}.axf"
( cd "$WORK/sym" && zip -q -r -X "$WORK/sym.zip" symbols ) && cp "$WORK/sym.zip" "$OUT/Twisted_Symbols.zip"
( cd editor-fx-sdk/build && zip -q -r -X "$WORK/fx.zip" Effects README.txt ) && cp "$WORK/fx.zip" "$OUT/PolyendTracker_CE_Effects.zip"
cp docs/Twisted_Song_Mode_Manual.pdf "$OUT/"
filled() { ! grep -HnE '__[A-Z_]+__' "$OUT/INSTALL_AND_RECOVERY.html" "$OUT/RELEASE_NOTES.md"; }
check "documents filled in" filled
cat > "$OUT/BUILD_INFO.txt" <<INFO
version: $VER
build: $BUILD
commit: $COMMIT
run: ${GITHUB_RUN_ID:-local}
firmware: $FW
firmware_sha256: $FW_SHA
accepted_source: $ACCEPTED
INFO
WANT="BUILD_INFO.txt $FW INSTALL_AND_RECOVERY.html PolyendTracker_CE_Effects.zip RELEASE_NOTES.md Recovery_Card_v1.20.1.zip TEST_RESULTS.txt Twisted_${VER}_SD_Card.zip Twisted_Song_Mode_Manual.pdf Twisted_Symbols.zip"
contents() {
  local h; h=$(ls "$OUT" | LC_ALL=C sort | tr '\n' ' '); echo "$h"
  [[ "$h" == "$(tr ' ' '\n' <<< "$WANT" | LC_ALL=C sort | tr '\n' ' ')" ]] &&
  unzip -p "$OUT/Twisted_${VER}_SD_Card.zip" "Firmware/$FW" | cmp - "$OUT/$FW" &&
  [[ $(unzip -Z1 "$OUT/Twisted_${VER}_SD_Card.zip" | grep -c '\.crbank$') == 10 ]] &&
  [[ "$(unzip -p "$OUT/Recovery_Card_v1.20.1.zip" "Firmware/$RECOVERY_FILE" | sha256sum | cut -d' ' -f1)" == "$RECOVERY_SHA" ]]
}
check "release files complete" contents
{ echo; [[ ${#FAILED[@]} == 0 ]] && echo "ALL RELEASE CHECKS PASSED" || printf 'FAILED: %s\n' "${FAILED[@]}"; } | tee -a "$REP"
( cd "$OUT" && LC_ALL=C sha256sum $(ls | grep -v SHA256SUMS.txt) > SHA256SUMS.txt )
{ echo "### Release files $VER, build $BUILD"; echo '```text'; cat "$OUT/SHA256SUMS.txt"; echo; grep -E '^(PASS|FAIL|ALL)' "$REP"; echo '```'; } >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
cat "$REP"; cat "$OUT/SHA256SUMS.txt"
[[ ${#FAILED[@]} == 0 ]]
