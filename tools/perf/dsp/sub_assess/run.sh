#!/usr/bin/env bash
# TWP-F04: measurements of the SUB engine (host renders of the firmware's own source; analysis in sub_assess.py).
#   tools/perf/dsp/sub_assess/run.sh [tree root] [output file]
# Host renders use -ffp-contract=off, as the DSP checks. Instruction counts on the emulated M7: tools/perf/arm/run_engine.sh.
set -eu
TREE=$(cd "${1:-$(git rev-parse --show-toplevel)}" && pwd); OUT=${2:-build/reports/sub_assess.txt}
HERE=$(cd "$(dirname "$0")" && pwd); B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F=(-w -std=gnu++20 -O2 -ffp-contract=off -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX
   '-DENGINE_HEADER="SubSynthVoice.h"' -DENGINE_CREATE=createSubSynth
   -I./include -I./config -I./source -I./synth -I./synth/engines -I./libs -I../util/include -I../util/3rdparty -I../synth/include)
( cd "$TREE/core" && g++ "${F[@]}" synth/engines/SubSynthVoice.cpp "$TREE/tools/perf/dsp/render_engine.cpp" -o "$B/render_sub" \
  && g++ "${F[@]}" synth/engines/SubSynthVoice.cpp "$HERE/retrig.cpp" -o "$B/retrig_sub" )
mkdir -p "$(dirname "$OUT")"
( cd "$B" && python3 "$HERE/sub_assess.py" "$(git -C "$TREE" rev-parse --short HEAD)" ) | tee "$OUT"
