#!/usr/bin/env bash
# Twisted Performance Recovery Programme - sample-player comparison (P3, review 08).
# Builds the firmware's AudioPlayMemory twice on the build machine - from the baseline commit and from
# this tree - and compares the renders sample for sample (compare_sample.py).
#   tools/perf/dsp/run_sample_checks.sh [baseline ref] [output file]
# TW_SELFTEST_BREAK=sample (CI self-test only): one output sample of the candidate is changed, so the
# comparison must fail.
set -u
BASE_REF="${1:-0129fc188a3bb5d425eff8beb6840b94243776ab}"
OUT="${2:-build/reports/sample_equivalence.txt}"
ROOT=$(git rev-parse --show-toplevel)
mkdir -p "$(dirname "$OUT")"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

git cat-file -e "$BASE_REF^{commit}" 2>/dev/null || git fetch -q --depth=1 origin "$BASE_REF" || true
if ! git cat-file -e "$BASE_REF^{commit}" 2>/dev/null; then
  echo "baseline $BASE_REF not available: sample-player comparison NOT RUN" | tee "$OUT"
  exit 1
fi
mkdir -p "$TMP/base"
git archive "$BASE_REF" core util/include util/3rdparty synth/include platforms/imx/source | tar -x -C "$TMP/base"

build() { # tree outBinary [extra flag]
  local t="$1" out="$2" extra="${3:-}" d inc
  d=$(mktemp -d -p "$TMP")
  ( cd "$t/core" || exit 1
    # the firmware's own include path (core/makefile), plus the host stand-in for the ARM helper header
    inc="-I$ROOT/tools/perf/dsp/host $(grep -m1 '^INCLUDES=' makefile | sed 's/^INCLUDES=//' | tr ' ' '\n' | grep '^-I' | sed 's|\${POLYUTIL_DIR}|../util|;s|\${POLYSYNTH_DIR}|../synth|' | tr '\n' ' ') -I../platforms/imx/source"
    local F="-w -std=gnu++20 -O2 ${TW_DSP_FP:--ffp-contract=off} -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY -DFW_VER_MAJOR=1 -DFW_VER_MINOR=20 -DFW_VER_PATCH=1 -DFW_VER_BETA=255 -DTWISTED_HOST_TEST -include cassert -include dspinst.h -Dstatic_assert(...)="
    for f in libs/Audio/play_memory*.cpp libs/Audio/effect_envelope.cpp source/util_math.cpp source/mtWavetableEnvelopes.cpp $(ls source/SdPaths.cpp 2>/dev/null); do
      g++ $F $inc -c "$f" -o "$d/$(basename "$f" .cpp).o" || exit 1
    done
    g++ $F $extra $inc -c "$ROOT/tools/perf/dsp/render_sample.cpp" -o "$d/render_sample.o" || exit 1
    g++ "$d"/*.o -o "$out" )
}

CAND_EXTRA=""
[[ "${TW_SELFTEST_BREAK:-}" == "sample" ]] && CAND_EXTRA="-DTW_SELFTEST_BREAK=1"
{
  echo "Sample-player equivalence, candidate $(git rev-parse HEAD) against baseline $BASE_REF"
  echo "host: $(g++ --version | head -1), -O2 ${TW_DSP_FP:--ffp-contract=off}"
  echo
  STATUS=0
  if git diff --quiet "$BASE_REF" HEAD -- core/libs/Audio/play_memory.h core/libs/Audio/play_memory.cpp core/libs/Audio/play_memory_akaizer.cpp core/libs/Audio/play_memory_beat_slice.cpp core/libs/Audio/play_memory_granular.cpp core/libs/Audio/play_memory_loop_backward.cpp core/libs/Audio/play_memory_loop_forward.cpp core/libs/Audio/play_memory_loop_pingpong.cpp core/libs/Audio/play_memory_single_shot.cpp core/libs/Audio/play_memory_slice.cpp core/libs/Audio/play_memory_wavetable.cpp core/libs/Audio/effect_envelope.cpp; then
    echo "sample player: source unchanged since the baseline, nothing to compare"
  elif build "$TMP/base" "$TMP/sample_base" && build "$ROOT" "$TMP/sample_cand" "$CAND_EXTRA"; then
    python3 "$ROOT/tools/perf/dsp/compare_sample.py" "$TMP/sample_base" "$TMP/sample_cand"
    [[ $? -eq 0 ]] || STATUS=1
  else
    echo "BUILD FAILED"
    STATUS=1
  fi
  echo
  echo "overall: $([[ $STATUS == 0 ]] && echo PASS || echo FAIL)"
} > "$OUT" 2>&1
cat "$OUT"
grep -q "^overall: PASS" "$OUT"
