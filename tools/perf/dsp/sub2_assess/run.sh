#!/usr/bin/env bash
# Twisted (Phase 2, TWP-F04): SUB2's measurements (host renders of the firmware's own source; analysis in sub2_assess.py).
#   tools/perf/dsp/sub2_assess/run.sh [output file]
# Host renders use -ffp-contract=off, as the DSP checks. Cost on the emulated M7: run_cost.sh.
set -eu
TREE=$(git rev-parse --show-toplevel); OUT=${1:-$TREE/build/reports/sub2_assess.txt}
HERE=$(cd "$(dirname "$0")" && pwd); B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F=(-w -std=gnu++20 -O2 -ffp-contract=off -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX
   -I./include -I./config -I./source -I./synth -I./synth/engines -I./libs -I../util/include -I../util/3rdparty -I../synth/include)
( cd "$TREE/core"
  g++ "${F[@]}" '-DENGINE_HEADER="Sub2SynthVoice.h"' -DENGINE_CREATE=createSub2Synth synth/engines/Sub2SynthVoice.cpp "$HERE/sequence.cpp" -o "$B/seq"
  g++ "${F[@]}" -DSUB2_NO_ADAA '-DENGINE_HEADER="Sub2SynthVoice.h"' -DENGINE_CREATE=createSub2Synth synth/engines/Sub2SynthVoice.cpp "$HERE/sequence.cpp" -o "$B/seq_noadaa"
  g++ "${F[@]}" '-DENGINE_HEADER="SubSynthVoice.h"' -DENGINE_CREATE=createSubSynth synth/engines/SubSynthVoice.cpp "$HERE/sequence.cpp" -o "$B/seq_sub" )
mkdir -p "$(dirname "$OUT")"; OUT=$(cd "$(dirname "$OUT")" && pwd)/$(basename "$OUT")
( cd "$B" && SUB2_REPORT="$OUT" python3 "$HERE/sub2_assess.py" "$(git -C "$TREE" rev-parse --short HEAD)" )
