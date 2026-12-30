#!/usr/bin/env bash
# compare_mono.sh <baseline commit>: random notes, samples, stereo tails and settings on two voices, the baseline's voices
# against this tree's, every output sample (CE-003). Fails too if hardly any block took the short way (nothing tested).
set -eu
ROOT=$(git rev-parse --show-toplevel); H="$ROOT/tools/perf/mono"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
git cat-file -e "$1^{commit}" 2>/dev/null || git fetch -q --depth=1 origin "$1"
mkdir "$T/base"; git archive "$1" core synth/include util/include util/3rdparty platforms/imx/source | tar -x -C "$T/base"
bash "$H/build_mono.sh" "$T/base" "$T/a"; bash "$H/build_mono.sh" "$ROOT" "$T/b" -DMONO
bad=0; short=0; all=0
for s in $(seq 1 60); do
  "$T/a" "$s" 1500 > "$T/oa" 2>/dev/null; "$T/b" "$s" 1500 > "$T/ob" 2> "$T/n"
  cmp -s "$T/oa" "$T/ob" && [[ -s "$T/oa" ]] || { echo "FAIL seed $s"; bad=$((bad+1)); }
  read -r n _ m _ < "$T/n"; short=$((short+n)); all=$((all+m))
done
echo "mono voices: 60 random runs, $bad differ; $short of $all mono voice blocks worked out once"
if [[ -n "${TW_ARM_GCC:-}" ]] && command -v qemu-system-arm > /dev/null; then # the firmware's compiler and processor
  bash "$ROOT/tools/perf/arm/run_mono.sh" "$T/base" "$T/arm_a" 2> /dev/null; bash "$ROOT/tools/perf/arm/run_mono.sh" "$ROOT" "$T/arm_b" 2> /dev/null
  echo "emulated Cortex-M7, eight tracks, before:"; cat "$T/arm_a"; echo "after:"; cat "$T/arm_b"
  a=$(grep '^sound ' "$T/arm_a"); [[ -n "$a" && "$a" == "$(grep '^sound ' "$T/arm_b")" ]] || { echo "FAIL: the sound differs"; bad=1; }
fi
[[ $bad -eq 0 && $((short*3)) -gt $all ]]
