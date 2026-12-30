#!/usr/bin/env bash
# build.sh <tree> <out binary>: the tree's own sample player, two channels (D6)
set -eu
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); d=$(mktemp -d); trap 'rm -rf "$d"' EXIT; cd "$1/core"
inc="-I$ROOT/tools/perf/dsp/host $(grep -m1 '^INCLUDES=' makefile | sed 's/^INCLUDES=//' | tr ' ' '\n' | grep '^-I' | sed 's|\${POLYUTIL_DIR}|../util|;s|\${POLYSYNTH_DIR}|../synth|' | tr '\n' ' ') -I../platforms/imx/source"
F="-w -std=gnu++20 -O2 -ffp-contract=off -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY -DFW_VER_MAJOR=1 -DFW_VER_MINOR=20 -DFW_VER_PATCH=1 -DFW_VER_BETA=255 -DTWISTED_HOST_TEST -include cassert -include dspinst.h -Dstatic_assert(...)="
for f in libs/Audio/play_memory*.cpp libs/Audio/effect_envelope.cpp source/util_math.cpp source/mtWavetableEnvelopes.cpp $(ls source/SdPaths.cpp 2>/dev/null) "$ROOT/tools/perf/stereo/render_stereo.cpp"; do g++ $F $inc -c "$f" -o "$d/$(basename "$f" .cpp).o"; done
g++ "$d"/*.o -o "$2"
