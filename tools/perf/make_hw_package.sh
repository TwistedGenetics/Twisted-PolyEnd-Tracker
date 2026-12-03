#!/usr/bin/env bash
# Twisted Performance Recovery Programme - hardware test package (CI, profiling builds).
# Everything the owner needs in one folder: diagnostic firmware, recovery firmware,
# SD-card files (plan + samples), tools, printable instructions, SHA-256 manifest.
set -euo pipefail
PKG=build/HardwareTestPackage
RECOVERY_TAG=v1.20.1
RECOVERY_FILE=TrackerPlus_Twisted_1.20.1.ptf
RECOVERY_SHA=3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da
SHA=$(git rev-parse --short=7 HEAD)
rm -rf "$PKG"
mkdir -p "$PKG/1_DIAGNOSTIC_FIRMWARE" "$PKG/2_RECOVERY_FIRMWARE" "$PKG/3_SD_CARD/PerfBench/Samples" "$PKG/3_SD_CARD/Firmware" "$PKG/4_TOOLS"

PERF=$(ls build/TrackerPlus_PERF_*.ptf | head -1)
cp "$PERF" "$PKG/1_DIAGNOSTIC_FIRMWARE/"
PERF_NAME=$(basename "$PERF")
PERF_SHA=$(sha256sum "$PERF" | cut -d' ' -f1)

gh release download "$RECOVERY_TAG" -p "$RECOVERY_FILE" -D "$PKG/2_RECOVERY_FIRMWARE" --clobber
GOT=$(sha256sum "$PKG/2_RECOVERY_FIRMWARE/$RECOVERY_FILE" | cut -d' ' -f1)
if [[ "$GOT" != "$RECOVERY_SHA" ]]; then
  echo "::error::recovery firmware hash $GOT does not match the recorded $RECOVERY_SHA"
  exit 1
fi

python3 tools/perf/make_bench_samples.py "$PKG/3_SD_CARD/PerfBench/Samples"
if ! diff -q "$PKG/3_SD_CARD/PerfBench/Samples/MANIFEST.sha256" tools/perf/bench/REFERENCE_MANIFEST.sha256; then
  echo "::warning::benchmark samples differ from the reference manifest (see diff below)"
  diff "$PKG/3_SD_CARD/PerfBench/Samples/MANIFEST.sha256" tools/perf/bench/REFERENCE_MANIFEST.sha256 || true
fi
# Smoke-only card: the full plan is NOT in the card folder. The owner copies it to the
# card by hand after the smoke test has passed (and the firmware holds it back anyway
# if it finds both).
cp tools/perf/package/SMOKE.txt "$PKG/3_SD_CARD/PerfBench/SMOKE.txt"
mkdir -p "$PKG/5_FULL_RUN_ONLY_AFTER_SMOKE_PASSED/PerfBench"
cp tools/perf/package/RUN.txt "$PKG/5_FULL_RUN_ONLY_AFTER_SMOKE_PASSED/PerfBench/RUN.txt"
# Both firmware files also sit in the card folder, so one copy puts them in /Firmware.
# The diagnostic firmware refuses to run its tests unless the recovery file is there
# and its SHA-256 is right.
cp "$PERF" "$PKG/2_RECOVERY_FIRMWARE/$RECOVERY_FILE" "$PKG/3_SD_CARD/Firmware/"
cp tools/perf/analyze_perf.py tools/perf/analyze_loopback.py tools/perf/package/verify_package.py "$PKG/4_TOOLS/"
# The recovery hash compiled into the diagnostic firmware must be the packaged one
[[ ! -e "$PKG/3_SD_CARD/PerfBench/RUN.txt" ]] || { echo "::error::the smoke-only card folder must not contain RUN.txt"; exit 1; }
grep -q "$RECOVERY_SHA" core/source/TwistedBench.cpp || { echo "::error::recovery hash in TwistedBench.cpp differs"; exit 1; }

sed -e "s/__PERF_FILE__/$PERF_NAME/g" -e "s/__PERF_SHA__/$PERF_SHA/g" \
    -e "s/__RECOVERY_FILE__/$RECOVERY_FILE/g" -e "s/__RECOVERY_SHA__/$RECOVERY_SHA/g" \
    -e "s/__COMMIT__/$SHA/g" tools/perf/package/INSTRUCTIONS.html > "$PKG/INSTRUCTIONS.html"

( cd "$PKG" && find . -type f ! -name MANIFEST.sha256 -print0 | sort -z | xargs -0 sha256sum > MANIFEST.sha256 )
python3 "$PKG/4_TOOLS/verify_package.py" "$PKG" --card "$PKG/3_SD_CARD"
echo "== hardware test package for $SHA"
cat "$PKG/MANIFEST.sha256" | grep -v "Samples/" 
du -sh "$PKG"
