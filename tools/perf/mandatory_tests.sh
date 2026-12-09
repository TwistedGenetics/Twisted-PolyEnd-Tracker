#!/usr/bin/env bash
# Twisted Performance Recovery Programme - mandatory host tests (review 06, item 5).
# Every test here must pass, or this script exits non-zero and the CI workflow fails:
# no firmware artifact and no hardware package is published from a build whose tests failed.
# A test that cannot be built or run counts as failed.
#
#   tools/perf/mandatory_tests.sh        (from the repository root)
#
# TW_SELFTEST_BREAK=<profiler|runner|crash|audit|sha|playback|dsp|heap> makes that one test fail on
# purpose, to prove that a failure reaches the workflow conclusion. Never set otherwise.
set -u
OUT=build/reports
mkdir -p "$OUT"
LOG="$OUT/mandatory_tests.txt"
SUMMARY="$OUT/mandatory_tests_summary.txt"
: > "$LOG"; : > "$SUMMARY"
BREAK="${TW_SELFTEST_BREAK:-}"
FAILED=0
TOTAL=0

brk() { [[ "$BREAK" == "$1" ]] && echo "-DTW_SELFTEST_BREAK=1"; }

run() { # name command...
  local name="$1"; shift
  TOTAL=$((TOTAL + 1))
  echo "[$name]" >> "$LOG"
  "$@" >> "$LOG" 2>&1
  local rc=$?
  echo "exit status: $rc" >> "$LOG"
  if [[ $rc -eq 0 ]]; then
    echo "PASS  $name" >> "$SUMMARY"
  else
    echo "FAIL  $name (exit status $rc)" >> "$SUMMARY"
    FAILED=$((FAILED + 1))
  fi
}

command -v g++ >/dev/null || { echo "FAIL  no host compiler: mandatory tests NOT RUN" | tee -a "$SUMMARY"; FAILED=1; }

INC="-I./include -I./config -I./source -I./synth -I./libs -I./libs/Audio -I./libs/Audio/utility -I./interface -I./FileManager -I./AudioEngine -I../util/include -I../util/3rdparty -I../synth/include -I../platforms/imx/source"
PFLAGS="-std=gnu++20 -Wall -Wextra -Wno-deprecated-declarations -pthread -DPLATFORM_IMX -DTW_PROFILER_NO_STACK_SCAN -DTW_PROFILER_TEST_HOOK=twTestHook -DTW_PROFILER_TEST_READ_HOOK=twTestReadHook -DFW_VER_MAJOR=0 -DFW_VER_MINOR=0 -DFW_VER_PATCH=0"
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
export ASAN_OPTIONS=detect_leaks=0
echo 'extern "C" { void _vStackTop(void){} void _vStackBase(void){} }' > /tmp/tw_stk.cpp

profiler_test() { # defines opt...
  local d="$1"; shift
  rm -f /tmp/tw_tp
  ( cd core && g++ $PFLAGS "$@" $d $(brk profiler) $INC source/Profiler.cpp ../tools/perf/test_profiler.cpp /tmp/tw_stk.cpp -o /tmp/tw_tp ) \
    && TW_PERF_DUMP=/tmp/tw_perf_sample.txt /tmp/tw_tp
}
run "profiler, release flags, -O2" profiler_test "" -O2
run "profiler, release flags, sanitizers" profiler_test "" $SAN
run "profiler, TWISTED_PERF, -O2" profiler_test "-DTWISTED_PERF=1" -O2
run "profiler, TWISTED_PERF, sanitizers" profiler_test "-DTWISTED_PERF=1" $SAN

analysis_tool() { python3 tools/perf/analyze_perf.py /tmp/tw_perf_sample.txt --out /tmp/tw_perf_summary; }
run "analysis tool on the formatter's own output" analysis_tool

sha_test() {
  rm -f /tmp/tw_sha
  printf '#include "TwistedSha256.h"\n#include <cstdio>\nint main(int,char**v){FILE*f=fopen(v[1],"rb");TwSha256 s;unsigned char b[5000];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.update(b,n);char h[65];s.finishHex(h);puts(h);return 0;}\n' > /tmp/tw_sha.cpp
  g++ -std=c++17 -O2 -Icore/source /tmp/tw_sha.cpp -o /tmp/tw_sha || return 1
  local bad=0 f want
  for f in core/source/Profiler.cpp /dev/null tools/perf/bench/REFERENCE_MANIFEST.sha256; do
    want=$(sha256sum "$f" | cut -d' ' -f1)
    [[ "$BREAK" == "sha" ]] && want="deliberately-wrong"
    if [[ "$(/tmp/tw_sha "$f")" == "$want" ]]; then echo "sha256 match: $f"; else echo "sha256 MISMATCH: $f"; bad=1; fi
  done
  return $bad
}
[[ -f core/source/TwistedSha256.h ]] && run "on-unit SHA-256 against sha256sum" sha_test

runner_test() {
  rm -f /tmp/tw_tbr
  ( cd core && g++ -std=gnu++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -DTWISTED_BENCH_HOST_TEST $(brk runner) -I./source \
      source/TwistedBenchCore.cpp ../tools/perf/test_bench_runner.cpp -o /tmp/tw_tbr ) && /tmp/tw_tbr
}
[[ -f core/source/TwistedBenchCore.cpp ]] && run "benchmark runner state machine (mock card and firmware)" runner_test

heap_walk_test() {
  rm -f /tmp/tw_hw
  g++ -std=gnu++20 -Wall -Wextra $SAN $(brk heap) -Icore/include tools/perf/test_heap_walk.cpp -o /tmp/tw_hw && /tmp/tw_hw
}
[[ -f tools/perf/test_heap_walk.cpp ]] && run "checked heap walk (TWP-067)" heap_walk_test

crash_test() { # defines
  rm -f /tmp/tw_ct
  g++ -std=gnu++20 -Wall -Wextra -Wno-deprecated-declarations $SAN -DTWISTED_HOST_TEST $1 $(brk crash) -Itools/perf/stubs \
    platforms/imx/source/TwistedCrash.cpp tools/perf/test_crash_trace.cpp -o /tmp/tw_ct && /tmp/tw_ct
}
if [[ -f tools/perf/test_crash_trace.cpp ]]; then
  run "crash recorder and boot trace, TWISTED_BOOT_TRACE" crash_test "-DTWISTED_BOOT_TRACE=1"
  run "crash recorder, no boot trace" crash_test ""
fi

[[ -f tools/perf/test_startup_audit.py ]] && run "start-up audit self-test" python3 tools/perf/test_startup_audit.py

loopback() { python3 tools/perf/analyze_loopback.py --self-test; }
[[ -f tools/perf/analyze_loopback.py ]] && run "loopback analyser self-test" loopback

playback_test() {
  rm -f /tmp/tw_tpm
  g++ -std=gnu++20 -O2 $(brk playback) tools/perf/test_playback_math.cpp -o /tmp/tw_tpm && ( cd core && /tmp/tw_tpm )
}
[[ -f tools/perf/test_playback_math.cpp ]] && run "sample-playback arithmetic candidates" playback_test

granular_index_test() {
  rm -f /tmp/tw_gi
  g++ -std=gnu++20 -O2 $(brk granindex) tools/perf/test_granular_index.cpp -o /tmp/tw_gi && /tmp/tw_gi
}
[[ -f tools/perf/test_granular_index.cpp ]] && run "granular envelope index: exact form against the division, every input" granular_index_test

sample_test() { bash tools/perf/dsp/run_sample_checks.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/sample_equivalence.txt"; }
[[ -f tools/perf/dsp/run_sample_checks.sh ]] && run "sample player: baseline against candidate, sample for sample" sample_test
sample_fma_test() { TW_DSP_FP="-ffp-contract=fast -mfma" bash tools/perf/dsp/run_sample_checks.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/sample_equivalence_fma.txt"; }
[[ -f tools/perf/dsp/run_sample_checks.sh ]] && grep -qw fma /proc/cpuinfo && run "sample player, multiply-add fused as in the firmware" sample_fma_test

lround_test() {
  rm -f /tmp/tw_lr
  g++ -std=gnu++20 -O2 $(brk lround) tools/perf/test_lround_equiv.cpp -o /tmp/tw_lr && /tmp/tw_lr
}
[[ -f tools/perf/test_lround_equiv.cpp ]] && run "lroundf: library routine against the inline instruction, every float value" lround_test

double_phase_test() {
  rm -f /tmp/tw_dp
  g++ -std=gnu++20 -O2 $(brk phase) -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -Icore/include -Icore/config -Icore/source -Icore/synth -Icore/synth/engines -Icore/libs -Iutil/include -Iutil/3rdparty -Isynth/include tools/perf/dsp/test_double_phase.cpp -o /tmp/tw_dp && /tmp/tw_dp
}
[[ -f tools/perf/dsp/test_double_phase.cpp ]] && run "JUNO chorus phase: fixed point against the double loop, step for step" double_phase_test

dsp_test() { bash tools/perf/dsp/run_dsp_checks.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/dsp_equivalence.txt"; }
[[ -f tools/perf/dsp/run_dsp_checks.sh ]] && run "deterministic DSP comparisons" dsp_test
# The firmware's compiler fuses a multiply and an add into one rounding where it can (GNU C's default,
# -ffp-contract=fast, with the FPU's VFMA). A change that moves a multiply away from its add changes that
# rounding without changing the source's arithmetic, and the pass above (fusing off) cannot see it.
# The same comparisons again with fusing on, so that such a change shows up as a difference.
dsp_fma_test() { TW_DSP_FP="-ffp-contract=fast -mfma" bash tools/perf/dsp/run_dsp_checks.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/dsp_equivalence_fma.txt"; }
[[ -f tools/perf/dsp/run_dsp_checks.sh ]] && grep -qw fma /proc/cpuinfo && run "deterministic DSP comparisons, multiply-add fused as in the firmware" dsp_fma_test

{
  echo
  echo "mandatory tests: $TOTAL run, $FAILED failed"
  [[ -n "$BREAK" ]] && echo "NOTE: TW_SELFTEST_BREAK=$BREAK was set: one failure is deliberate"
} >> "$SUMMARY"

echo "===== mandatory_tests.txt"; cat "$LOG"
[[ -f "$OUT/dsp_equivalence.txt" ]] && { echo "===== dsp_equivalence.txt"; cat "$OUT/dsp_equivalence.txt"; }
echo "===== mandatory_tests_summary.txt"; cat "$SUMMARY"
if [[ $FAILED -ne 0 ]]; then
  echo "::error::mandatory host tests failed ($FAILED of $TOTAL)"
  exit 1
fi
exit 0
