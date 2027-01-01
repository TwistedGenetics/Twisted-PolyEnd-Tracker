#!/usr/bin/env bash
# build_seq.sh <tree> <out> <test.cpp> [more flags]: the tree's own sequencer, on a computer
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); OUT=$2; MAIN=$(realpath "$3"); FLAGS=${4:-}; d=$(mktemp -d); trap 'rm -rf "$d"' EXIT; cd "$1/core"
printf 'asm(".macro cpsid x\\n.endm\\n.macro cpsie x\\n.endm");\n' > "$d/cps.h"
inc="-I$HERE/../perf/dsp/host $(grep -m1 '^INCLUDES=' makefile | sed 's/^INCLUDES=//' | tr ' ' '\n' | grep '^-I' | sed 's|\${POLYUTIL_DIR}|../util|;s|\${POLYSYNTH_DIR}|../synth|' | tr '\n' ' ') -I../platforms/imx/source"
F="-w -std=gnu++20 -O1 -g -fno-access-control -fno-stack-protector -fpermissive -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY -DFW_VER_MAJOR=1 -DFW_VER_MINOR=20 -DFW_VER_PATCH=1 -DFW_VER_BETA=255 -DTWISTED_HOST_TEST -include cstring -include cassert -include dspinst.h -include $d/cps.h -Dstatic_assert(...)= $FLAGS"
printf 'namespace ducking { void noteOn(int, int) {} }\n' > "$d/ducking_none.cpp"
for f in source/mtSequencer.cpp source/mtSequencer_patternEdit.cpp source/util_math.cpp FileManager/fileManagerSong.cpp $(ls source/PatternTools.cpp 2>/dev/null) $(ls libs/ElapsedMillis/elapsedMillis.cpp 2>/dev/null) $([[ $FLAGS == *PATTERN_SCREEN* ]] && echo interface/patternEditor/tPatternTools.cpp ) $([[ $FLAGS == *REAL_SONG* ]] && echo FileManager/TwistedSong.cpp) "$d/ducking_none.cpp" "$MAIN"; do g++ $F $inc -c "$f" -o "$d/$(basename "$f" .cpp).o" & done; wait
g++ -no-pie "$d"/*.o -o "$OUT"
