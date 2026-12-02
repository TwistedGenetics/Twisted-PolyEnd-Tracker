#!/usr/bin/env bash
# Twisted Performance Recovery Programme - Phase 0 build reports.
# Run from the repository root after `make all`. Writes build/reports/.
# Reports only: nothing here changes the firmware.
set -u
TOOLCHAIN="${TOOLCHAIN:-}"
if [[ -z "$TOOLCHAIN" ]]; then
  if [[ -x agt/10.3/bin/arm-none-eabi-gcc ]]; then TOOLCHAIN="$PWD/agt/10.3/bin/arm-none-eabi-"; else TOOLCHAIN="arm-none-eabi-"; fi
fi
OUT=build/reports
mkdir -p "$OUT"
COMMIT=$(git rev-parse HEAD)

{
  echo "commit: $COMMIT"
  echo "date_utc: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "custom_defines: ${CUSTOM_DEFINES:-<none>}"
  echo
  echo "== compiler =="
  "${TOOLCHAIN}gcc" --version | head -1
  "${TOOLCHAIN}gcc" -v 2>&1 | tail -3
  echo
  echo "== compile flags (makefiles) =="
  for mf in core/makefile platforms/imx/makefile platforms/mk66/makefile; do
    echo "--- $mf"
    grep -nE "^(COMPILER_OPTIONS|CPP_OPTIONS|CC_OPTIONS|DEFINES)" "$mf"
    grep -nE "\-Xlinker" "$mf"
  done
} > "$OUT/toolchain_and_flags.txt" 2>&1

: > "$OUT/hashes.txt"
for f in build/*.ptf; do [[ -f "$f" ]] && sha256sum "$f" >> "$OUT/hashes.txt"; done

report_image() { # name axf objdirs...
  local name="$1" axf="$2"; shift 2
  [[ -f "$axf" ]] || { echo "missing $axf" >> "$OUT/missing.txt"; return; }
  sha256sum "$axf" >> "$OUT/hashes.txt"
  "${TOOLCHAIN}size" -A -x "$axf" > "$OUT/${name}_sections.txt"
  "${TOOLCHAIN}size" "$axf" >> "$OUT/${name}_sections.txt"
  # Largest symbols with their section: name, size, type
  "${TOOLCHAIN}nm" -S -C --size-sort -r "$axf" | head -300 > "$OUT/${name}_top_symbols.txt"
  # Code placed in ITC (fast RAM) and the audio hot sections
  "${TOOLCHAIN}objdump" -t -C "$axf" | awk '$4 ~ /ramfunc|audio_ram|itc|ITC/' | sort -k5 -r | head -300 > "$OUT/${name}_fast_ram_symbols.txt" || true
  local map="${axf%.axf}.map"
  [[ -f "$map" ]] && cp "$map" "$OUT/${name}.map"
  # Stack usage: every function, largest first (from -fstack-usage .su files)
  find "$@" -name '*.su' -print0 2>/dev/null | xargs -0 cat 2>/dev/null \
    | awk -F'\t' '{print $2 "\t" $3 "\t" $1}' | sort -t$'\t' -k1,1nr | head -400 > "$OUT/${name}_stack_usage.txt"
}

report_image TrackerPlus platforms/imx/build-PLUS/TrackerPlus.axf platforms/imx/build-PLUS core/build-IMX-PLUS
report_image TrackerMini platforms/imx/build-MINI/TrackerMini.axf platforms/imx/build-MINI core/build-IMX-MINI
report_image PolyendTracker platforms/mk66/build/PolyendTracker.axf platforms/mk66/build core/build-MK66-ORIGINAL

# Linker region usage lines from the build log, when there is one
[[ -f build_output.log ]] && grep -E "Building|Memory region|FLASH:|RAM:|EXTERNAL_RAM:|QSPI_FLASH:|SRAM_DTC:|SRAM_ITC:|SRAM_OC:" build_output.log > "$OUT/linker_regions.txt"

# Host test of the profiler arithmetic (runs on the build machine, not the Tracker)
if command -v g++ >/dev/null; then
  ( cd core
    INC="-I./include -I./config -I./source -I./synth -I./libs -I./libs/Audio -I./libs/Audio/utility -I./interface -I./FileManager -I./AudioEngine -I../util/include -I../util/3rdparty -I../synth/include -I../platforms/imx/source"
    echo 'extern "C" { void _vStackTop(void){} void _vStackBase(void){} }' > /tmp/tw_stk.cpp
    for D in "" "-DTWISTED_PERF=1"; do
      echo "[host test ${D:-release}]"
      g++ -std=gnu++20 -O2 -Wno-deprecated-declarations -DPLATFORM_IMX -DFW_VER_MAJOR=0 -DFW_VER_MINOR=0 -DFW_VER_PATCH=0 $D $INC \
        source/Profiler.cpp ../tools/perf/test_profiler.cpp /tmp/tw_stk.cpp -o /tmp/tw_tp && /tmp/tw_tp
    done ) > "$OUT/profiler_host_test.txt" 2>&1
fi
ls -l "$OUT"

# Also print the short reports into the CI log, so they can be read without
# downloading the artifact
for f in toolchain_and_flags.txt hashes.txt linker_regions.txt profiler_host_test.txt \
         TrackerPlus_sections.txt TrackerMini_sections.txt PolyendTracker_sections.txt; do
  [[ -f "$OUT/$f" ]] && { echo "===== $f"; cat "$OUT/$f"; }
done
for f in TrackerPlus_stack_usage.txt TrackerPlus_top_symbols.txt; do
  [[ -f "$OUT/$f" ]] && { echo "===== $f (first 40)"; head -40 "$OUT/$f"; }
done
exit 0
