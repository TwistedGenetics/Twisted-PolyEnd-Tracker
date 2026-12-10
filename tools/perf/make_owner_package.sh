#!/usr/bin/env bash
# Twisted Performance Recovery Programme - final owner package of the production candidate fd914ed.
# Production firmware (the ordinary build: no developer profiling), the diagnostic firmware built from the same
# source in the same run (diag_too), the known-good v1.20.1 recovery firmware, a SHA-256 manifest and short
# printable instructions. Tracker+ only.
# Refuses any other firmware source, a production file that is not the reviewed one, and any developer build option.
# Run from the repository root after the build, with the packaging files in TW_PKGFILES (default tools/perf/package).
set -euo pipefail
SOURCE=fd914edf2195f2ee977e748f6c3b10b30a268a66   # reviewed production candidate (OD-010 to OD-014)
PROD_SHA=09a984eefe3d5419b696bbc5d69a887b4fe4adbe9ea781bea8bc33717bfe0050  # its production firmware, CI 48657454144
BASELINE=1dff845b088104306589aa0fe8a0f73821bdc249  # main, firmware v1.20.1
RECOVERY_TAG=v1.20.1
RECOVERY_FILE=TrackerPlus_Twisted_1.20.1.ptf
RECOVERY_SHA=3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da
FILES="${TW_PKGFILES:-tools/perf/package}"
TC="${TW_TOOLCHAIN:-$PWD/agt/10.3/bin/arm-none-eabi-}"
SHORT=${SOURCE:0:7}
PKG=build/OwnerPackage_${SHORT}
PROD=build/TrackerPlus_CE_${SHORT}.ptf
DIAG=build/TrackerPlus_DIAG_${SHORT}.ptf
PROD_AXF=platforms/imx/build-PLUS/TrackerPlus.axf
DIAG_AXF=${TW_DIAG_TREE:-/tmp/tw_diag}/platforms/imx/build-PLUS/TrackerPlus.axf
fail() { echo "::error::$*"; exit 1; }

# 1. Source and build options
[[ "$(git rev-parse HEAD)" == "$SOURCE" ]] || fail "firmware source $(git rev-parse HEAD) is not the reviewed candidate $SOURCE (run with firmware_ref=$SOURCE)"
[[ -z "${CUSTOM_DEFINES:-}" ]] || fail "the production firmware was built with developer options: $CUSTOM_DEFINES"
[[ -z "${TW_EXPECT_FW_SHA:-}" || "$TW_EXPECT_FW_SHA" == "$PROD_SHA" ]] || fail "expect_fw_sha $TW_EXPECT_FW_SHA is not the reviewed $PROD_SHA"

# 2. Unchanged from v1.20.1: processor clock, Tracker+ memory map, heap size, resident sample memory
git diff --quiet "$BASELINE" HEAD -- platforms/imx/board platforms/imx/source/Drivers/Cpu.cpp \
    platforms/imx/linker/TrackerPlus core/source/mtStructs.h \
  || fail "clock set-up, memory map or sample memory differs from v1.20.1"
diff <(git show "$BASELINE:platforms/imx/linker/linkerScript.ld" | grep -E "_HeapSize|_StackSize") \
     <(grep -E "_HeapSize|_StackSize" platforms/imx/linker/linkerScript.ld) || fail "heap or stack size differs from v1.20.1"
echo "clock, memory map, heap, stack and SAMPLE_MEMORY_SIZE: as v1.20.1"

# 3. Firmware files: the reviewed production file, the diagnostic file, nothing else for Tracker+
[[ -f "$PROD" ]] || fail "no $PROD"
[[ -f "$DIAG" ]] || fail "no $DIAG (run with diag_too)"
EXTRA=$(ls build/TrackerPlus_*.ptf | grep -vxF -e "$PROD" -e "$DIAG" || true)
[[ -z "$EXTRA" ]] || fail "unexpected Tracker+ firmware beside the candidate: $EXTRA"
GOT=$(sha256sum "$PROD" | cut -d' ' -f1)
[[ "$GOT" == "$PROD_SHA" ]] || fail "production firmware $GOT is not the reviewed file $PROD_SHA"
DIAG_SHA=$(sha256sum "$DIAG" | cut -d' ' -f1)
echo "production firmware is the reviewed file: $PROD_SHA"

# 4. Images: crash recorder and fault vectors in both; no profiling in production; profiler in diagnostic
python3 -I "$FILES/check_image.py" "$TC" "$PROD_AXF" production
python3 -I "$FILES/check_image.py" "$TC" "$DIAG_AXF" diagnostic

# 5. Recovery firmware: the published v1.20.1 file, checked against its recorded hash
rm -rf "$PKG"
mkdir -p "$PKG/1_PRODUCTION_FIRMWARE" "$PKG/2_DIAGNOSTIC_FIRMWARE" "$PKG/3_SD_CARD/Firmware" "$PKG/4_TOOLS" \
         "$PKG/5_RECOVERY_CARD/Firmware"
gh release download "$RECOVERY_TAG" -p "$RECOVERY_FILE" -D "$PKG/5_RECOVERY_CARD/Firmware" --clobber
GOT=$(sha256sum "$PKG/5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" | cut -d' ' -f1)
[[ "$GOT" == "$RECOVERY_SHA" ]] || fail "recovery firmware $GOT does not match the recorded $RECOVERY_SHA"

# 6. Package
PROD_NAME=$(basename "$PROD"); DIAG_NAME=$(basename "$DIAG")
cp "$PROD" "$PKG/1_PRODUCTION_FIRMWARE/"
cp "$DIAG" "$PKG/2_DIAGNOSTIC_FIRMWARE/"
cp "$PROD" "$PKG/5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" "$PKG/3_SD_CARD/Firmware/"
cp "$FILES/verify_package.py" "$PKG/4_TOOLS/"
sed -e "s/__PROD_FILE__/$PROD_NAME/g" -e "s/__PROD_SHA__/$PROD_SHA/g" \
    -e "s/__DIAG_FILE__/$DIAG_NAME/g" -e "s/__DIAG_SHA__/$DIAG_SHA/g" \
    -e "s/__RECOVERY_FILE__/$RECOVERY_FILE/g" -e "s/__RECOVERY_SHA__/$RECOVERY_SHA/g" \
    -e "s/__COMMIT__/$SHORT/g" "$FILES/OWNER_INSTRUCTIONS.html" > "$PKG/INSTRUCTIONS.html"
grep -q "__[A-Z_]*__" "$PKG/INSTRUCTIONS.html" && fail "unfilled placeholder in INSTRUCTIONS.html"

EXPECT=$(printf '%s\n' "./1_PRODUCTION_FIRMWARE/$PROD_NAME" "./2_DIAGNOSTIC_FIRMWARE/$DIAG_NAME" \
  "./3_SD_CARD/Firmware/$PROD_NAME" "./3_SD_CARD/Firmware/$RECOVERY_FILE" "./4_TOOLS/verify_package.py" \
  "./5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" "./INSTRUCTIONS.html" | sort)
HAVE=$(cd "$PKG" && find . -type f | sort)
[[ "$EXPECT" == "$HAVE" ]] || { echo "$HAVE"; fail "unexpected package contents"; }
( cd "$PKG" && find . -type f ! -name MANIFEST.sha256 -print0 | sort -z | xargs -0 sha256sum > MANIFEST.sha256 )
python3 -I "$PKG/4_TOOLS/verify_package.py" "$PKG" --card "$PKG/3_SD_CARD"
python3 -I "$PKG/4_TOOLS/verify_package.py" "$PKG" --recovery-card "$PKG/5_RECOVERY_CARD"

{
  echo "### Owner package, production candidate $SHORT"
  echo '```text'
  cat "$PKG/MANIFEST.sha256"
  echo
  echo "production firmware = reviewed file (CI 48657454144); recovery = published $RECOVERY_TAG"
  echo "image checks: crash recorder, fault vectors and report in both; profiling absent (production), present (diagnostic); TWP-067 heap-damage watch diagnostic only; no benchmark runner"
  echo "clock, Tracker+ memory map, heap, stack, SAMPLE_MEMORY_SIZE: as v1.20.1"
  echo '```'
} | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
du -sh "$PKG"
