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

# Profiler code as compiled for the Tracker+ (review 01, IR-005: the calibration
# must call the real start / stop code), and where the perf data was placed
if [[ -f platforms/imx/build-PLUS/TrackerPlus.axf ]]; then
  AXF=platforms/imx/build-PLUS/TrackerPlus.axf
  "${TOOLCHAIN}objdump" -d -C --no-show-raw-insn "$AXF" \
    | awk '/^[0-9a-f]+ <(Profiler::|twPerfCount|enableAudioInterrupt|disableAudioInterrupt)/{p=1} /^$/{p=0} p' \
    > "$OUT/TrackerPlus_profiler_disasm.txt"
  {
    echo "== perf symbols: address size type name (0x2020/0x2000 = OC/DTC, 0x8 = SDRAM, 0x0 = ITC)"
    "${TOOLCHAIN}nm" -S -C "$AXF" | grep -E "twPerfCounters|windowStore|slotStore|twPerfCount$|Profiler::startMeasuringAudio|Profiler::stopMeasuringAudio|AudioStream::allocate"
    echo
    echo "== calls made inside Profiler::calibrate"
    awk '/<Profiler::calibrate\(\)>:/{p=1;next} /^[0-9a-f]+ </{if(p)exit} p' "$OUT/TrackerPlus_profiler_disasm.txt" | grep -E "\sbl?x?\s" | sed 's/^ *[0-9a-f]*:\s*//' | sort | uniq -c
  } > "$OUT/TrackerPlus_perf_placement.txt"
fi

# Memory by region, software-double hotspots on the audio path, ITC contents
# (review 02: memory recovery investigation and initial hotspot investigation)
if [[ -f platforms/imx/build-PLUS/TrackerPlus.axf ]] && command -v python3 >/dev/null; then
  AXF=platforms/imx/build-PLUS/TrackerPlus.axf
  "${TOOLCHAIN}nm" -S -C --size-sort "$AXF" > /tmp/tw_nm.txt
  "${TOOLCHAIN}objdump" -d -C --no-show-raw-insn "$AXF" > /tmp/tw_dis.txt
  python3 tools/perf/memory_hotspot_scan.py /tmp/tw_nm.txt /tmp/tw_dis.txt "$OUT/TrackerPlus_memory_hotspots.txt"
fi

# Linker region usage lines from the build log, when there is one
[[ -f build_output.log ]] && grep -E "Building|Memory region|FLASH:|RAM:|EXTERNAL_RAM:|QSPI_FLASH:|SRAM_DTC:|SRAM_ITC:|SRAM_OC:" build_output.log > "$OUT/linker_regions.txt"

# Host test of the profiler arithmetic (runs on the build machine, not the Tracker)
if command -v g++ >/dev/null; then
  ( cd core
    INC="-I./include -I./config -I./source -I./synth -I./libs -I./libs/Audio -I./libs/Audio/utility -I./interface -I./FileManager -I./AudioEngine -I../util/include -I../util/3rdparty -I../synth/include -I../platforms/imx/source"
    echo 'extern "C" { void _vStackTop(void){} void _vStackBase(void){} }' > /tmp/tw_stk.cpp
    FLAGS="-std=gnu++20 -Wall -Wextra -Wno-deprecated-declarations -pthread -DPLATFORM_IMX -DTW_PROFILER_NO_STACK_SCAN -DTW_PROFILER_TEST_HOOK=twTestHook -DTW_PROFILER_TEST_READ_HOOK=twTestReadHook -DFW_VER_MAJOR=0 -DFW_VER_MINOR=0 -DFW_VER_PATCH=0"
    for D in "" "-DTWISTED_PERF=1"; do
      for OPT in "-O2" "-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"; do
        echo "[host test ${D:-release} ${OPT}]"
        g++ $FLAGS $OPT $D $INC source/Profiler.cpp ../tools/perf/test_profiler.cpp /tmp/tw_stk.cpp -o /tmp/tw_tp \
          && ASAN_OPTIONS=detect_leaks=0 TW_PERF_DUMP=/tmp/tw_perf_sample.txt /tmp/tw_tp; echo "exit status: $?"
      done
    done
    echo "[analysis tool on the formatter's own output: expect 3 valid, 1 rejected]"
    python3 ../tools/perf/analyze_perf.py /tmp/tw_perf_sample.txt --out /tmp/tw_perf_summary; echo "exit status: $?"
    echo "[SHA-256 used for the on-card recovery firmware check, against sha256sum]"
    printf '#include "TwistedSha256.h"\n#include <cstdio>\nint main(int,char**v){FILE*f=fopen(v[1],"rb");TwSha256 s;unsigned char b[5000];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.update(b,n);char h[65];s.finishHex(h);puts(h);}\n' > /tmp/tw_sha.cpp
    if [[ -f source/TwistedSha256.h ]] && g++ -std=c++17 -O2 -Isource /tmp/tw_sha.cpp -o /tmp/tw_sha; then
      for f in source/Profiler.cpp /dev/null ../tools/perf/bench/REFERENCE_MANIFEST.sha256; do
        [[ "$(/tmp/tw_sha $f)" == "$(sha256sum $f | cut -d' ' -f1)" ]] && echo "sha256 match: $f" || echo "sha256 MISMATCH: $f"
      done
    fi
    if [[ -f source/TwistedBenchCore.cpp ]]; then
      echo "[benchmark runner state machine, mock card and firmware, ASan+UBSan]"
      g++ -std=gnu++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -DTWISTED_BENCH_HOST_TEST -I./source \
        source/TwistedBenchCore.cpp ../tools/perf/test_bench_runner.cpp -o /tmp/tw_tbr \
        && ASAN_OPTIONS=detect_leaks=0 /tmp/tw_tbr; echo "exit status: $?"
    fi
    echo "[loopback analyser self-test]"
    python3 ../tools/perf/analyze_loopback.py --self-test; echo "exit status: $?"
  ) > "$OUT/profiler_host_test.txt" 2>&1
fi
ls -l "$OUT"

# Also print the short reports into the CI log, so they can be read without
# downloading the artifact
for f in toolchain_and_flags.txt hashes.txt linker_regions.txt profiler_host_test.txt TrackerPlus_perf_placement.txt \
         TrackerPlus_sections.txt TrackerMini_sections.txt PolyendTracker_sections.txt; do
  [[ -f "$OUT/$f" ]] && { echo "===== $f"; cat "$OUT/$f"; }
done
[[ -f "$OUT/TrackerPlus_memory_hotspots.txt" ]] && { echo "===== TrackerPlus_memory_hotspots.txt"; cat "$OUT/TrackerPlus_memory_hotspots.txt"; }
for f in TrackerPlus_stack_usage.txt TrackerPlus_top_symbols.txt; do
  [[ -f "$OUT/$f" ]] && { echo "===== $f (first 40)"; head -40 "$OUT/$f"; }
done
exit 0
