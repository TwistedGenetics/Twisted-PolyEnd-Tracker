#!/usr/bin/env bash
# Twisted Performance Recovery Programme - deterministic DSP comparisons (host / CI).
# Builds each changed synth engine twice - from the baseline commit and from this tree -
# and compares the renders sample by sample (compare_engine.py).
#   tools/perf/dsp/run_dsp_checks.sh [baseline ref] [output file]
# Baseline default: the instrumentation baseline 0129fc1 (engine code identical to main).
set -u
BASE_REF="${1:-0129fc188a3bb5d425eff8beb6840b94243776ab}"
OUT="${2:-build/reports/dsp_equivalence.txt}"
ROOT=$(git rev-parse --show-toplevel)
mkdir -p "$(dirname "$OUT")"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

git cat-file -e "$BASE_REF^{commit}" 2>/dev/null || git fetch -q --depth=1 origin "$BASE_REF" || true
if ! git cat-file -e "$BASE_REF^{commit}" 2>/dev/null; then
  echo "baseline $BASE_REF not available: DSP comparison NOT RUN" | tee "$OUT"
  exit 1
fi
mkdir -p "$TMP/base"
git archive "$BASE_REF" core/synth core/include core/config core/source core/libs/crafty synth/include util/include util/3rdparty \
  | tar -x -C "$TMP/base"

# TW_SELFTEST_BREAK=dsp (CI self-test only): the candidate's renderer flips one bit of one sample, so the
# comparison must report a difference and this script must fail.
CAND_EXTRA=""
[[ "${TW_SELFTEST_BREAK:-}" == "dsp" ]] && CAND_EXTRA="-DTW_SELFTEST_BREAK=1"

build() { # tree engineFile header createFn outBinary [extra flag]
  ( cd "$1/core" && g++ -w -std=gnu++20 -O2 -ffp-contract=off -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX ${6:-} \
      "-DENGINE_HEADER=\"$3\"" -DENGINE_CREATE="$4" \
      -I./include -I./config -I./source -I./synth -I./synth/engines -I./synth/crafty -I./libs -I./libs/crafty \
      -I../util/include -I../util/3rdparty -I../synth/include \
      "synth/engines/$2" "$ROOT/tools/perf/dsp/render_engine.cpp" -o "$5" )
}

{
  echo "DSP equivalence, candidate $(git rev-parse HEAD) against baseline $BASE_REF"
  echo "host: $(g++ --version | head -1), -O2 -ffp-contract=off"
  echo
  STATUS=0
  # engine  source file  header  factory
  while read -r NAME FILE HEADER CREATE; do
    [[ -z "$NAME" ]] && continue
    if git diff --quiet "$BASE_REF" HEAD -- "core/synth/engines/$FILE" core/synth/engines/TwistedPresetVoice.h; then
      echo "== $NAME: source unchanged since the baseline, nothing to compare"
      echo
      continue
    fi
    echo "== $NAME"
    if build "$TMP/base" "$FILE" "$HEADER" "$CREATE" "$TMP/${NAME}_base" && build "$ROOT" "$FILE" "$HEADER" "$CREATE" "$TMP/${NAME}_cand" "$CAND_EXTRA"; then
      # the comparison's own exit status decides, not grep's (TWP-057)
      python3 "$ROOT/tools/perf/dsp/compare_engine.py" "$NAME" "$TMP/${NAME}_base" "$TMP/${NAME}_cand" | grep -v "^baseline:\|^candidate:"
      [[ ${PIPESTATUS[0]} -eq 0 ]] || STATUS=1
    else
      echo "BUILD FAILED"
      STATUS=1
    fi
    echo
  done <<'LIST'
juno JunoSynthVoice.cpp JunoSynthVoice.h createJunoSynth
reese ReeseSynthVoice.cpp ReeseSynthVoice.h createReeseSynth
sub SubSynthVoice.cpp SubSynthVoice.h createSubSynth
LIST
  if [[ -f "$ROOT/tools/perf/dsp/test_phase.cpp" ]]; then
    echo "== phaseToFloat rounding test"
    ( cd "$ROOT/core" && g++ -w -std=gnu++20 -O2 -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -I./include -I./config -I./source -I./synth -I./synth/engines -I./libs \
        -I../util/include -I../util/3rdparty -I../synth/include ../tools/perf/dsp/test_phase.cpp -o "$TMP/tphase" && "$TMP/tphase" ) || STATUS=1
  fi
  echo
  echo "overall: $([[ $STATUS == 0 ]] && echo PASS || echo FAIL)"
} 2>&1 | tee "$OUT"
grep -q "^overall: PASS" "$OUT"
