#!/bin/bash
# Twisted: CRAFTY, JUNO, REESE, SUB and the audio graph's master section (graph_bench.cpp) from the baseline and from this tree, each built with the
# firmware's compiler and options and run on QEMU's Cortex-M7. Every case's hash must be equal.
#   compare_arm.sh <baseline commit> <report file>
# TW_ARM_GCC: the compiler's bin directory (CI: agt/10.3/bin). TW_SELFTEST_BREAK=arm: the candidate's
# CRAFTY bench flips one bit of one hash, so this must fail (CI self-test).
set -u
BASE_REF=$1; OUT=$2; ROOT=$(git rev-parse --show-toplevel); HERE="$ROOT/tools/perf/arm"
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
git cat-file -e "$BASE_REF^{commit}" 2>/dev/null || git fetch -q --depth=1 origin "$BASE_REF" || true
mkdir -p "$TMP/base"
git archive "$BASE_REF" core synth/include util/include util/3rdparty | tar -x -C "$TMP/base"
h() { grep "hash" "$1" | sed 's/, [0-9]* instructions.*//'; }
m() { grep "instructions per block" "$1" | sed 's/.*, \([0-9]*\) instructions.*/\1/' | awk '{s+=$1} END {if (NR) printf "%.0f", s/NR; else print "none"}'; }
{
  echo "ARM equivalence (firmware compiler $("${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}/arm-none-eabi-gcc" --version | head -1)), candidate $(git rev-parse HEAD) against $BASE_REF"
  STATUS=0
  BRK=""; [[ "${TW_SELFTEST_BREAK:-}" == "arm" ]] && BRK="-DTW_SELFTEST_BREAK=1"
  bash "$HERE/run_crafty.sh" "$TMP/base" "$TMP/crafty_base.txt" || STATUS=1
  TW_BENCH_DEFS="$BRK" bash "$HERE/run_crafty.sh" "$ROOT" "$TMP/crafty_cand.txt" || STATUS=1
  D=$(diff <(h "$TMP/crafty_base.txt") <(h "$TMP/crafty_cand.txt") | grep -c '^>')
  echo "crafty: $D of $(h "$TMP/crafty_cand.txt" | wc -l) cases differ; instructions per block, mean: baseline $(m "$TMP/crafty_base.txt"), candidate $(m "$TMP/crafty_cand.txt")"
  [[ "$D" == 0 && $(h "$TMP/crafty_cand.txt" | wc -l) -gt 0 ]] || STATUS=1
  while read -r NAME FILE CREATE; do
    bash "$HERE/run_engine.sh" "$TMP/base" "$FILE" "$CREATE" "$TMP/${NAME}_base.txt" || STATUS=1
    bash "$HERE/run_engine.sh" "$ROOT" "$FILE" "$CREATE" "$TMP/${NAME}_cand.txt" || STATUS=1
    D=$(diff <(h "$TMP/${NAME}_base.txt") <(h "$TMP/${NAME}_cand.txt") | grep -c '^>')
    echo "$NAME ($(head -1 "$TMP/${NAME}_cand.txt")): $D of $(h "$TMP/${NAME}_cand.txt" | wc -l) cases differ; instructions per block, mean: baseline $(m "$TMP/${NAME}_base.txt"), candidate $(m "$TMP/${NAME}_cand.txt")"
    [[ "$D" == 0 && $(h "$TMP/${NAME}_cand.txt" | wc -l) -gt 0 ]] || STATUS=1
  done <<'LIST'
juno JunoSynthVoice.cpp createJunoSynth
reese ReeseSynthVoice.cpp createReeseSynth
sub SubSynthVoice.cpp createSubSynth
LIST
  # the master section: send mixers, delay, reverb, track and send mixers, meters, output limiters; every
  # phase's hash covers the output, the meters and the objects' own state at the phase's end
  bash "$HERE/run_graph.sh" "$TMP/base" "$TMP/graph_base.txt" || STATUS=1
  bash "$HERE/run_graph.sh" "$ROOT" "$TMP/graph_cand.txt" || STATUS=1
  D=$(diff <(h "$TMP/graph_base.txt") <(h "$TMP/graph_cand.txt") | grep -c '^>')
  echo "graph: $D of $(h "$TMP/graph_cand.txt" | wc -l) cases differ; instructions per block, mean: baseline $(m "$TMP/graph_base.txt"), candidate $(m "$TMP/graph_cand.txt")"
  for PH in sound tail silence change; do
    echo "  graph phase $PH, instructions per block, mean: baseline $(grep " $PH:" "$TMP/graph_base.txt" | sed 's/.*, \([0-9]*\) instructions.*/\1/' | awk '{s+=$1} END {if (NR) printf "%.0f", s/NR}'), candidate $(grep " $PH:" "$TMP/graph_cand.txt" | sed 's/.*, \([0-9]*\) instructions.*/\1/' | awk '{s+=$1} END {if (NR) printf "%.0f", s/NR}')"
  done
  [[ "$D" == 0 && $(h "$TMP/graph_cand.txt" | wc -l) -gt 0 ]] || STATUS=1
  # the eight sample tracks' voice chains into the master section (voice_bench.cpp); every phase's hash
  # covers the outputs, the meters and every object's state at the phase's end
  bash "$HERE/run_voice.sh" "$TMP/base" "$TMP/voice_base.txt" || STATUS=1
  bash "$HERE/run_voice.sh" "$ROOT" "$TMP/voice_cand.txt" || STATUS=1
  D=$(diff <(h "$TMP/voice_base.txt") <(h "$TMP/voice_cand.txt") | grep -c '^>')
  echo "voice: $D of $(h "$TMP/voice_cand.txt" | wc -l) cases differ; instructions per block, mean: baseline $(m "$TMP/voice_base.txt"), candidate $(m "$TMP/voice_cand.txt")"
  for PH in sound idle idle2 idle4; do
    echo "  voice phase $PH, instructions per block, mean: baseline $(grep " $PH:" "$TMP/voice_base.txt" | sed 's/.*, \([0-9]*\) instructions.*/\1/' | awk '{s+=$1} END {if (NR) printf "%.0f", s/NR}'), candidate $(grep " $PH:" "$TMP/voice_cand.txt" | sed 's/.*, \([0-9]*\) instructions.*/\1/' | awk '{s+=$1} END {if (NR) printf "%.0f", s/NR}')"
  done
  [[ "$D" == 0 && $(h "$TMP/voice_cand.txt" | wc -l) -gt 0 ]] || STATUS=1
  # OD-013: the synth parts' post-fader soft clip with the cached gain against the SDK's own, in this tree
  bash "$HERE/run_softclip.sh" "$ROOT" "$TMP/softclip.txt" || STATUS=1
  cat "$TMP/softclip.txt"
  echo "overall: $([[ $STATUS == 0 ]] && echo PASS || echo FAIL)"
} 2>&1 | tee "$OUT"
grep -q "^overall: PASS" "$OUT"
