#!/usr/bin/env bash
# Twisted (Phase 2, TWP-F04): SUB2 and classic SUB on QEMU's Cortex-M7 with the firmware's compiler (run_engine.sh).
#   tools/perf/dsp/sub2_assess/run_cost.sh [output file]
set -eu
TREE=$(git rev-parse --show-toplevel); OUT=${1:-$TREE/build/reports/sub2_cost.txt}; HERE=$(cd "$(dirname "$0")" && pwd)
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
python3 -I "$HERE/make_cases.py" > "$HERE/sub2_cases.h" # beside the bench (git ignores it)
mkdir -p "$(dirname "$OUT")"
TW_BENCH_SRC="$HERE/sub2_bench.cpp" bash "$TREE/tools/perf/arm/run_engine.sh" "$TREE" Sub2SynthVoice.cpp createSub2Synth "$B/sub2.txt"
bash "$TREE/tools/perf/arm/run_engine.sh" "$TREE" SubSynthVoice.cpp createSubSynth "$B/sub.txt"
{ echo "SUB2 on the emulated Cortex-M7 ($(git -C "$TREE" rev-parse --short HEAD)), instructions per 128-sample block (estimates)"
  grep -v "^worst" "$B/sub2.txt" | grep "instructions" | awk '{for(i=1;i<=NF;i++){if($i=="mean")m=$(i+1);if($i=="largest")l=$(i+1)} print m, l}' | tr -d , | sort -n -k2 \
    | awk '{m[NR]=$1; l[NR]=$2} END {printf "  the %d presets: mean per block, median %d; largest block, median %d, highest %d\n", NR, m[int((NR+1)/2)], l[int((NR+1)/2)], l[NR]}'
  grep -v "^worst" "$B/sub2.txt" | grep "instructions" | tr -d , | awk '{for(i=1;i<=NF;i++) if($i=="largest") print $(i+1)"\t"$0}' \
    | sort -n | tail -3 | cut -f2 | sed 's/^/  costliest: /'
  grep "^worst" "$B/sub2.txt" | sed 's/^/  /' 
  echo "classic SUB, the random cases of engine_bench:"
  grep "instructions per block" "$B/sub.txt" | sed 's/.*, \([0-9]*\) instructions.*/\1/' | sort -n | awk '{a[NR]=$1} END {printf "  median %d, largest %d (%d cases)\n", a[int((NR+1)/2)], a[NR], NR}'
} | tee "$OUT"
