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
g++ -std=gnu++20 $F -I"$C/synth/engines" "$ROOT/tools/crafty_library/recall_test.cpp" "$B"/cr_patch.o "$B"/cr_text.o "$B"/cr_inst.o "$B"/cr_synth.o "$B"/cr_wt.o "$B"/cr_fx.o "$B"/cr_filter.o "$B"/cr_arp.o -lm -o "$OUT/recall_test"
# the firmware's CraftyTables.cpp and Favourites.cpp for the host: the clock is the test's own
sed 's/return Tracker::getInstance()->getPlatform()->getTimer()->\(millis\|micros\)();/return testClock_\1();/; s/Tracker::getInstance()->getPlatform()->getTimer()->micros()/1/; s/#include "Tracker.h"/extern unsigned testMs; inline unsigned testClock_millis() { return testMs; } inline unsigned testClock_micros() { return 0; }/' "$C/synth/engines/CraftyTables.cpp" > "$B/table_restart.cpp"
FAV="$C/synth/engines/Favourites.cpp"
g++ -std=gnu++20 $F -I"$C/synth/engines" "$ROOT/tools/crafty_library/browser_test.cpp" "$FAV" "$B/table_restart.cpp" -I"$C/libs" -o "$OUT/browser_test"
g++ -std=gnu++20 $F -I"$C/synth/engines" "$ROOT/tools/crafty_library/bank_test.cpp" "$C/synth/engines/CraftyBanks.cpp" "$C/synth/engines/CraftyTableRefs.cpp" "$B/table_restart.cpp" "$FAV" -I"$C/libs" "$B"/cr_patch.o "$B"/cr_text.o "$B"/cr_inst.o "$B"/cr_synth.o "$B"/cr_wt.o "$B"/cr_fx.o "$B"/cr_filter.o "$B"/cr_arp.o -lm -o "$OUT/bank_test"
# the CRAFTY voice itself (as run_dsp_checks.sh builds it), for stage_test
V="-w -O2 -ffp-contract=off -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX -I$C/include -I$C/config -I$C/source -I$C/synth -I$C/synth/engines -I$C/synth/crafty -I$C/libs -I$C/libs/crafty -I$ROOT/util/include -I$ROOT/util/3rdparty -I$ROOT/synth/include"
( cd "$C" && g++ -std=gnu++20 $V -c synth/engines/CraftyTables.cpp -o "$B/tables.o" && g++ -std=gnu++20 $V -c synth/engines/CraftySynthVoice.cpp -o "$B/voice.o" \
  && g++ -std=gnu++20 $V -c synth/engines/Favourites.cpp -o "$B/fav.o" && g++ -std=gnu++20 $V -c "$ROOT/tools/perf/dsp/crafty_host_stub.cpp" -o "$B/stub.o" && g++ -std=gnu++20 $V -c "$ROOT/tools/crafty_library/stage_test.cpp" -o "$B/stage.o" )
g++ "$B"/cr_*.o "$B"/tables.o "$B"/fav.o "$B"/voice.o "$B"/stub.o "$B"/stage.o -lm -o "$OUT/stage_test"
# a part saved and loaded (part_test), with the voice's own presets
( cd "$C" && for f in CraftyLibrary CraftyBanks CraftyTableRefs; do g++ -std=gnu++20 $V -c synth/engines/$f.cpp -o "$B/lib_$f.o"; done \
  && g++ -std=gnu++20 $V -c "$B/table_restart.cpp" -o "$B/lib_tables.o" && g++ -std=gnu++20 $V -I"$ROOT/tools/crafty_library" -c "$ROOT/tools/crafty_library/part_test.cpp" -o "$B/part.o" )
g++ "$B"/cr_*.o "$B"/lib_*.o "$B"/fav.o "$B"/voice.o "$B"/stub.o "$B"/part.o -lm -o "$OUT/part_test"
# the library screen itself (library_ui_test), with stand-ins for the screen around it
S="$ROOT/tools/crafty_library/ui_stub"
( cd "$C" && g++ -std=gnu++20 ${V/-I$C\/include/-I$S -I$C/include} -I"$C/interface/instrumentEditor" -I"$C/interface" -I"$ROOT/tools/crafty_library" "$ROOT/tools/crafty_library/library_ui_test.cpp" "$ROOT/platforms/imx/source/util_string.cpp" \
  "$B"/cr_*.o "$B"/lib_*.o "$B"/fav.o "$B"/voice.o "$B"/stub.o -lm -o "$OUT/library_ui_test" )
