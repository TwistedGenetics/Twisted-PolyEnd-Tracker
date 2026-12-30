#!/usr/bin/env bash
# compare_mono.sh <baseline commit>: random notes, samples, stereo tails and settings on two voices, the baseline's voices
# against this tree's, every output sample (CE-003), and streamed samples with late reads and cut notes (TWP-084). Fails too if hardly any block took the short way (nothing tested).
set -eu
ROOT=$(git rev-parse --show-toplevel); H="$ROOT/tools/perf/mono"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
git cat-file -e "$1^{commit}" 2>/dev/null || git fetch -q --depth=1 origin "$1"
mkdir "$T/base"; git archive "$1" core synth/include util/include util/3rdparty platforms/imx/source | tar -x -C "$T/base"
bash "$H/build_mono.sh" "$T/base" "$T/a"; bash "$H/build_mono.sh" "$ROOT" "$T/b" -DMONO
bad=0; short=0; all=0; old=0
say() { echo "FAIL seed $s: $*"; bad=$((bad+1)); }
for s in $(seq 1 60); do
  n() { "$T/b" "$s" 1500 "$@" 2> "$T/n"; }; o() { "$T/a" "$s" 1500 "$@" 2> /dev/null; }
  a=$(n ram); read -r x _ y _ < "$T/n"; short=$((short+x)); all=$((all+y))
  [[ -n "$a" && "$a" == "$(o ram)" ]] || say "samples in RAM sound different"
  # Streamed samples (TWP-084): the left side as before; the right side now does what the left does
  a=$(n stream); b=$(o stream); [[ "${a% *}" == "${b% *}" ]] || say "streamed: the left side sounds different"
  [[ "$a" == "$(n stream full)" ]] || say "streamed: sharing changes the sound"
  a=$(n stream sym); b=$(n swap sym); [[ "$a" == "${b#* } ${b% *}" ]] || say "streamed: left and right are not treated alike"
  a=$(o stream sym); b=$(o swap sym); [[ "$a" == "${b#* } ${b% *}" ]] || old=$((old+1))
done
echo "voices: 60 random runs, $bad faults; $short of $all mono voice blocks worked out once; the baseline treats left and right differently in $old"
if [[ -n "${TW_ARM_GCC:-}" ]] && command -v qemu-system-arm > /dev/null; then # the firmware's compiler and processor
  bash "$ROOT/tools/perf/arm/run_mono.sh" "$T/base" "$T/arm_a" 2> /dev/null; bash "$ROOT/tools/perf/arm/run_mono.sh" "$ROOT" "$T/arm_b" 2> /dev/null
  echo "emulated Cortex-M7, eight tracks, before:"; cat "$T/arm_a"; echo "after:"; cat "$T/arm_b"
  a=$(grep '^sound ' "$T/arm_a"); [[ -n "$a" && "$a" == "$(grep '^sound ' "$T/arm_b")" ]] || { echo "FAIL: the sound differs"; bad=1; }
fi
[[ $bad -eq 0 && $((short*3)) -gt $all ]]
