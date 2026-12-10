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

# Sizes of the Twisted synth engines' functions (perf P4: what a compiler option costs)
if [[ -f platforms/imx/build-PLUS/TrackerPlus.axf ]]; then
  {
    echo "== Twisted engine functions in the Tracker+ image: size (bytes), address, name"
    "${TOOLCHAIN}nm" -S -C --size-sort -r platforms/imx/build-PLUS/TrackerPlus.axf \
      | grep -E "(Juno|Reese|Sub|Chiptune|Dx7|FmSynth|Crafty)[A-Za-z]*SynthVoice|cr_synth_render|cr_filt_run|cr_fx_|cr_inst_render" \
      | awk '{sz=strtonum("0x"$2); a=$1; $1=$2=$3=""; printf "%7d  %s %s\n", sz, a, $0; total+=sz} END {printf "%7d  total\n", total}' | cut -c1-170
    echo
    echo "== calls to the maths library, whole Tracker+ image (call sites)"
    "${TOOLCHAIN}objdump" -d platforms/imx/build-PLUS/TrackerPlus.axf \
      | grep -oE "blx?[[:space:]]+[0-9a-f]+ <(sqrtf|sqrt|powf|pow|expf|exp|logf|log|log2f|log10f|sinf|cosf|tanf|tanhf|fmodf|fmod|floorf|ceilf|roundf|lroundf|fabsf|atanf|atan2f|exp2f)>" \
      | sed -E 's/.*<(.*)>/\1/' | sort | uniq -c | sort -rn
    echo
    echo "== the library's lroundf as linked (for test_lround_equiv.cpp; absent if every call was expanded inline)"
    "${TOOLCHAIN}objdump" -d --disassemble=lroundf platforms/imx/build-PLUS/TrackerPlus.axf | grep -E "^\s*[0-9a-f]+:" | sed 's/\t/ /g' | head -60
  } > "$OUT/engine_function_sizes.txt"
fi

# Linker region usage lines from the build log, when there is one
[[ -f build_output.log ]] && grep -E "Building|Memory region|FLASH:|RAM:|EXTERNAL_RAM:|QSPI_FLASH:|SRAM_DTC:|SRAM_ITC:|SRAM_OC:" build_output.log > "$OUT/linker_regions.txt"

# Sample-player routines: where each lives and how big it is (P3)
if [[ -f platforms/imx/build-PLUS/TrackerPlus.axf ]]; then
  {
    echo "== AudioPlayMemory update routines, Tracker+: size address name (0x0... = ITC fast RAM, 0x6... = flash)"
    "${TOOLCHAIN}nm" -S -C platforms/imx/build-PLUS/TrackerPlus.axf \
      | grep -E "AudioPlayMemory::(update[A-Za-z]*|envelopeUpdate|lowerVolume3dB)\(" \
      | awk '{sz=strtonum("0x"$2); a=$1; $1=$2=$3=""; printf "%7d  %s %s\n", sz, a, $0}' | sort -k3
    echo
    echo "== everything in ITC fast RAM, Tracker+, largest first: size address name"
    "${TOOLCHAIN}nm" -S -C --size-sort -r platforms/imx/build-PLUS/TrackerPlus.axf \
      | awk '{a=strtonum("0x"$1); if (a >= 8 && a < 0x20000 && ($3=="T"||$3=="t"||$3=="W"||$3=="w")) {sz=strtonum("0x"$2); n=$0; sub(/^[^ ]+ [^ ]+ [^ ]+ /,"",n); printf "%7d  %s  %s\n", sz, $1, substr(n,1,110); total+=sz; c++}} END {printf "%7d  total in %d routines\n", total, c}'
  } > "$OUT/sample_player_functions.txt"
  echo "===== sample_player_functions.txt"; cat "$OUT/sample_player_functions.txt"
fi

# OD-011/OD-012: what ITC code calls in flash, and what in ITC no interrupt can reach, Tracker+ (the placement
# lists itc_hot.ld and the OD-012 attributes come from these; a change in either shows here)
if [[ -f platforms/imx/build-PLUS/TrackerPlus.axf && -f platforms/imx/build-PLUS/TrackerPlus.map ]]; then
  {
    echo "== flash functions called from ITC (size, own section or shared, their flash callees, ITC callers)"
    python3 tools/perf/itc_hot_scan.py platforms/imx/build-PLUS/TrackerPlus.axf platforms/imx/build-PLUS/TrackerPlus.map \
      "${TOOLCHAIN}objdump" "${TOOLCHAIN}nm" --list
    echo
    echo "== ITC functions no interrupt can reach"
    python3 tools/perf/itc_cold_scan.py platforms/imx/build-PLUS/TrackerPlus.axf "${TOOLCHAIN}objdump" "${TOOLCHAIN}nm" --list
  } > "$OUT/TrackerPlus_itc_scans.txt" 2>&1 || true
fi

# Host tests are run by tools/perf/mandatory_tests.sh, which fails the build (review 06).
ls -l "$OUT"

# Also print the short reports into the CI log, so they can be read without
# downloading the artifact
for f in toolchain_and_flags.txt hashes.txt linker_regions.txt TrackerPlus_perf_placement.txt \
         TrackerPlus_sections.txt TrackerMini_sections.txt PolyendTracker_sections.txt; do
  [[ -f "$OUT/$f" ]] && { echo "===== $f"; cat "$OUT/$f"; }
done
[[ -f "$OUT/TrackerPlus_memory_hotspots.txt" ]] && { echo "===== TrackerPlus_memory_hotspots.txt"; cat "$OUT/TrackerPlus_memory_hotspots.txt"; }
[[ -f "$OUT/engine_function_sizes.txt" ]] && { echo "===== engine_function_sizes.txt"; head -45 "$OUT/engine_function_sizes.txt"; sed -n '/== calls to the maths library/,$p' "$OUT/engine_function_sizes.txt"; }
for f in TrackerPlus_stack_usage.txt TrackerPlus_top_symbols.txt; do
  [[ -f "$OUT/$f" ]] && { echo "===== $f (first 40)"; head -40 "$OUT/$f"; }
done
exit 0
