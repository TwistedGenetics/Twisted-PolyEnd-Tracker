#!/usr/bin/env bash
# Twisted (TWP-F02): builds the host tools of the CRAFTY preset library from this tree into <out dir>.
#   tools/crafty_library/build.sh <out dir>
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); OUT=$1; mkdir -p "$OUT"
C="$ROOT/core"
F="-O2 -ffp-contract=off -w -DFEATURE_SYNTH -DTWISTED_HOST_TEST -I$C/synth/crafty -I$C/synth -I$C/include -I$C/config"
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
for c in "$C"/synth/crafty/*.c; do gcc $F -c "$c" -o "$B/$(basename "$c" .c).o"; done
gcc $F -c "$ROOT/tools/crafty_library/crafty_render.c" -o "$B/render.o"
gcc "$B"/*.o -lm -o "$OUT/crafty_render"
g++ -std=gnu++20 $F -I"$C/synth/engines" "$ROOT/tools/crafty_library/patch_tool.cpp" "$B"/cr_patch.o "$B"/cr_text.o "$B"/cr_inst.o "$B"/cr_synth.o "$B"/cr_wt.o "$B"/cr_fx.o "$B"/cr_filter.o "$B"/cr_arp.o -lm -o "$OUT/patch_tool"
g++ -std=gnu++20 $F -I"$C/synth/engines" "$ROOT/tools/crafty_library/mutate_test.cpp" "$B"/cr_patch.o "$B"/cr_text.o "$B"/cr_inst.o "$B"/cr_synth.o "$B"/cr_wt.o "$B"/cr_fx.o "$B"/cr_filter.o "$B"/cr_arp.o -lm -o "$OUT/mutate_test"
