#!/usr/bin/env bash
# Twisted Phase 2 - the owner package of the CRAFTY corrections (independent review of fc60c05: PASS, 23 Dec).
# Production firmware (the ordinary build: no developer profiling), the diagnostic firmware built from the same source
# in the same run (diag_too), the CRAFTY preset library for the SD card, the known-good v1.20.1 recovery firmware, a
# SHA-256 manifest, the symbols of both images and short printable instructions. Tracker+ only.
# Refuses any other firmware source, any developer build option, a production file other than the expected one (when
# expect_fw_sha is given), library banks that do not check, and anything but 512 CRAFTY and 128 SUB2 presets.
# Run from the repository root after the build, with the packaging files in TW_PKGFILES (default tools/perf/package).
set -euo pipefail
SOURCE=fc60c05e7713549b2921ec8c54d7267468e22396   # 9254890 with the reviewed corrections TWP-073, 074 and 075 (fix/phase2-crafty)
TESTED=925489043fa345a7a55a93508e28856b788a9c43   # accepted on the owner's Tracker+, 23 Dec
BASELINE=1dff845b088104306589aa0fe8a0f73821bdc249  # main, firmware v1.20.1
PRODUCTION=fd914edf2195f2ee977e748f6c3b10b30a268a66 # the production candidate this builds on (left unchanged)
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
BANKS_SRC=tools/crafty_library/library/Banks
fail() { echo "::error::$*"; exit 1; }

# 1. Source and build options
[[ "$(git rev-parse HEAD)" == "$SOURCE" ]] || fail "firmware source $(git rev-parse HEAD) is not the Phase 2 candidate $SOURCE (run with firmware_ref=$SOURCE)"
[[ -z "${CUSTOM_DEFINES:-}" ]] || fail "the production firmware was built with developer options: $CUSTOM_DEFINES"

# 2. Unchanged from v1.20.1: processor clock, Tracker+ memory map, heap size, resident sample memory
git diff --quiet "$BASELINE" HEAD -- platforms/imx/board platforms/imx/source/Drivers/Cpu.cpp \
    platforms/imx/linker/TrackerPlus core/source/mtStructs.h \
  || fail "clock set-up, memory map or sample memory differs from v1.20.1"
diff <(git show "$BASELINE:platforms/imx/linker/linkerScript.ld" | grep -E "_HeapSize|_StackSize") \
     <(grep -E "_HeapSize|_StackSize" platforms/imx/linker/linkerScript.ld) || fail "heap or stack size differs from v1.20.1"
echo "clock, memory map, heap, stack and SAMPLE_MEMORY_SIZE: as v1.20.1"
# Sound, project files and sample handling: the very sources of the build the owner accepted
git diff --quiet "$TESTED" HEAD -- core/synth/crafty core/synth/engines/CraftySynthVoice.cpp core/synth/engines/CraftyPatchModel.h \
    core/synth/engines/CraftyMutate.cpp core/synth/engines/CraftyMutate.h core/synth/Synth.cpp core/synth/registry.cpp \
    core/AudioEngine core/libs core/source core/include core/FileManager synth platforms util \
  || fail "sound engine, project format, file manager or platform sources differ from ${TESTED:0:7}"
OTHER=$(git diff --name-only "$TESTED" HEAD -- core/synth/engines | grep -vE '/Crafty(Banks|Library|Tables|TableRefs)\.(cpp|h)$' || true)
[[ -z "$OTHER" ]] || fail "another synth engine changed: $OTHER"
echo "sound engines, audio, project format, sample handling, platform: sources identical to ${TESTED:0:7}"

# 3. Firmware files: the production file and the diagnostic file, nothing else for Tracker+
[[ -f "$PROD" ]] || fail "no $PROD"
[[ -f "$DIAG" ]] || fail "no $DIAG (run with diag_too)"
EXTRA=$(ls build/TrackerPlus_*.ptf | grep -vxF -e "$PROD" -e "$DIAG" || true)
[[ -z "$EXTRA" ]] || fail "unexpected Tracker+ firmware beside the candidate: $EXTRA"
PROD_SHA=$(sha256sum "$PROD" | cut -d' ' -f1)
DIAG_SHA=$(sha256sum "$DIAG" | cut -d' ' -f1)
[[ -z "${TW_EXPECT_FW_SHA:-}" || "$TW_EXPECT_FW_SHA" == "$PROD_SHA" ]] || fail "production firmware $PROD_SHA is not the expected $TW_EXPECT_FW_SHA"
echo "production firmware $PROD_SHA, diagnostic $DIAG_SHA"

# 4. Images: crash recorder and fault vectors in both; no profiling in production; profiler in diagnostic
python3 -I "$FILES/check_image.py" "$TC" "$PROD_AXF" production
python3 -I "$FILES/check_image.py" "$TC" "$DIAG_AXF" diagnostic

# 5. Presets: the CRAFTY library (10 banks, 512 presets) checks as the firmware checks it; SUB2 has 128 presets
CHECK=$(python3 -I tools/crafty_library/bank_check.py "$BANKS_SRC"/*.crbank | tail -1)
echo "CRAFTY library: $CHECK"
[[ "$CHECK" == "10 banks, 512 presets, 0 faults" ]] || fail "CRAFTY library banks: $CHECK"
N_SUB2=$(grep -c '^  { "' core/synth/engines/Sub2Presets.inc)
grep -q "std::array<Preset, 128> kPresets" core/synth/engines/Sub2Presets.inc && [[ "$N_SUB2" == 128 ]] \
  || fail "SUB2 presets: $N_SUB2"
echo "SUB2: 128 presets in the firmware"

# 6. Recovery firmware: the published v1.20.1 file, checked against its recorded hash
rm -rf "$PKG"
mkdir -p "$PKG/1_PRODUCTION_FIRMWARE" "$PKG/2_DIAGNOSTIC_FIRMWARE" "$PKG/3_SD_CARD/Firmware" \
         "$PKG/3_SD_CARD/Crafty/Banks/Library" "$PKG/4_TOOLS" "$PKG/5_RECOVERY_CARD/Firmware" "$PKG/6_SYMBOLS"
gh release download "$RECOVERY_TAG" -p "$RECOVERY_FILE" -D "$PKG/5_RECOVERY_CARD/Firmware" --clobber
GOT=$(sha256sum "$PKG/5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" | cut -d' ' -f1)
[[ "$GOT" == "$RECOVERY_SHA" ]] || fail "recovery firmware $GOT does not match the recorded $RECOVERY_SHA"

# 7. Package
PROD_NAME=$(basename "$PROD"); DIAG_NAME=$(basename "$DIAG")
cp "$PROD" "$PKG/1_PRODUCTION_FIRMWARE/"
cp "$DIAG" "$PKG/2_DIAGNOSTIC_FIRMWARE/"
cp "$PROD" "$DIAG" "$PKG/5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" "$PKG/3_SD_CARD/Firmware/"
cp "$BANKS_SRC"/*.crbank "$PKG/3_SD_CARD/Crafty/Banks/Library/"
cp "$FILES/verify_package.py" "$PKG/4_TOOLS/"
# The symbols of exactly these images: a caller or crash address can be looked up without another build
PROD_SYM=TrackerPlus_CE_${SHORT}.axf; DIAG_SYM=TrackerPlus_DIAG_${SHORT}.axf
cp "$PROD_AXF" "$PKG/6_SYMBOLS/$PROD_SYM"
cp "$DIAG_AXF" "$PKG/6_SYMBOLS/$DIAG_SYM"
sed -e "s/__PROD_FILE__/$PROD_NAME/g" -e "s/__PROD_SHA__/$PROD_SHA/g" \
    -e "s/__DIAG_FILE__/$DIAG_NAME/g" -e "s/__DIAG_SHA__/$DIAG_SHA/g" \
    -e "s/__RECOVERY_FILE__/$RECOVERY_FILE/g" -e "s/__RECOVERY_SHA__/$RECOVERY_SHA/g" \
    -e "s/__BANKS__/10/g" -e "s/__PRESETS__/512/g" \
    -e "s/__COMMIT__/$SHORT/g" "$FILES/OWNER_INSTRUCTIONS.html" > "$PKG/INSTRUCTIONS.html"
grep -q "__[A-Z_]*__" "$PKG/INSTRUCTIONS.html" && fail "unfilled placeholder in INSTRUCTIONS.html"

EXPECT=$( { printf '%s\n' "./1_PRODUCTION_FIRMWARE/$PROD_NAME" "./2_DIAGNOSTIC_FIRMWARE/$DIAG_NAME" \
  "./3_SD_CARD/Firmware/$PROD_NAME" "./3_SD_CARD/Firmware/$DIAG_NAME" "./3_SD_CARD/Firmware/$RECOVERY_FILE" \
  "./6_SYMBOLS/$PROD_SYM" "./6_SYMBOLS/$DIAG_SYM" \
  "./4_TOOLS/verify_package.py" "./5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" "./INSTRUCTIONS.html"
  for b in "$BANKS_SRC"/*.crbank; do echo "./3_SD_CARD/Crafty/Banks/Library/$(basename "$b")"; done; } | sort)
HAVE=$(cd "$PKG" && find . -type f | sort)
[[ "$EXPECT" == "$HAVE" ]] || { echo "$HAVE"; fail "unexpected package contents"; }
( cd "$PKG" && find . -type f ! -name MANIFEST.sha256 -print0 | sort -z | xargs -0 sha256sum > MANIFEST.sha256 )
python3 -I tools/crafty_library/bank_check.py "$PKG/3_SD_CARD/Crafty/Banks/Library"/*.crbank | tail -1
python3 -I "$PKG/4_TOOLS/verify_package.py" "$PKG" --card "$PKG/3_SD_CARD"
python3 -I "$PKG/4_TOOLS/verify_package.py" "$PKG" --recovery-card "$PKG/5_RECOVERY_CARD"

{
  echo "### CRAFTY corrections owner package, candidate $SHORT (on production candidate ${PRODUCTION:0:7})"
  echo '```text'
  cat "$PKG/MANIFEST.sha256"
  echo
  echo "production firmware $PROD_SHA; diagnostic $DIAG_SHA (same source, profiler on, no runner); recovery = published $RECOVERY_TAG"
  echo "image checks: crash recorder, fault vectors and report in both; profiling absent (production), present (diagnostic); TWP-067 heap-damage watch diagnostic only; no benchmark runner"
  echo "CRAFTY library: $CHECK; SUB2: 128 presets"
  echo "clock, Tracker+ memory map, heap, stack, SAMPLE_MEMORY_SIZE: as v1.20.1"
  echo "sound engines, audio, project format, sample handling, platform: sources identical to ${TESTED:0:7}"
  echo '```'
} | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
du -sh "$PKG"
