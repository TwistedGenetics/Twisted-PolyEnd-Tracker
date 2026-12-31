#!/usr/bin/env bash
# test_display.sh: 400 random screen actions on the firmware's display code (emulated Cortex-M7, modelled display chip). The pictures
# must be the same with normal transfers, with every 7th background transfer failing and with half the memory for display lists;
# display_sim.cpp also stops when a list is written before the swap, changed while it is sent or swapped too early.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../.." && pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
"$HERE/run_display.sh" "$ROOT" "$T/a" "-DDISPLAY_C -DTW_PICTURES_ONLY" || { cat "$T/a"; exit 1; }
"$HERE/run_display.sh" "$ROOT" "$T/b" "-DDISPLAY_C -DTW_PICTURES_ONLY -DTW_FAIL" || { cat "$T/b"; exit 1; }
"$HERE/run_display.sh" "$ROOT" "$T/c" "-DDISPLAY_C -DTW_PICTURES_ONLY -DTW_ARENA_WORDS=5000" || { cat "$T/c"; exit 1; }
cat "$T/a"; grep -q 'dropped commands 0, overflows 0' "$T/a"; cmp "$T/a" "$T/b"; cmp "$T/a" "$T/c"
echo "display: same pictures in all three runs"
