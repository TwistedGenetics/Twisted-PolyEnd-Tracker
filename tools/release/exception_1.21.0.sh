#!/usr/bin/env bash
# Twisted release: the one exception to "all release checks passed", for one saved build only (ChatGPT, 25 Dec 2026).
# Run 51785418784 built and tested the firmware, but four comparisons had looked in a wrong folder. They passed afterwards
# on the same files, without a build, in run 51790093017. Everything is pinned: no other run, file or evidence can use this.
#   exception_1.21.0.sh <release folder> <version> <commit> <run id> <firmware SHA-256> <VERIFICATION_RESULTS.txt>
set -euo pipefail
D="$1"; EV="$6"
FW_SHA=094d6fb1455d31e3d2564aa3704c88b9dec2a7310d3f98c825df7ad367698d73
RESULTS_SHA=a642f813810889e798472d1a4e216faac1c179b0c2cf6276fe33dd1236aebd1c    # the original TEST_RESULTS.txt, four checks failed
EVIDENCE_SHA=669ab6c3608e9310a9d09c798b24afc0b75cc279b27ed88c8cb16a29d59f180b   # VERIFICATION_RESULTS.txt of run 51790093017
fail() { echo "::error::no exception: $*"; exit 1; }
[[ "$2 $3 $4 $5" == "1.21.0 ca2a076d8179e258837d8ac1ef4fc046ba3cbe40 51785418784 $FW_SHA" ]] || fail "another version, commit, run or firmware"
[[ "$(sha256sum "$D/TEST_RESULTS.txt" | cut -d' ' -f1)" == "$RESULTS_SHA" ]] || fail "other test results"
[[ -f "$EV" && "$(sha256sum "$EV" | cut -d' ' -f1)" == "$EVIDENCE_SHA" ]] || fail "the verification evidence is missing or another file"
grep -qxF "ALL OUTSTANDING CHECKS PASSED for $FW_SHA" "$EV" || fail "the outstanding checks did not all pass"
echo "exception for run $4: its four outstanding checks passed in run 51790093017"
