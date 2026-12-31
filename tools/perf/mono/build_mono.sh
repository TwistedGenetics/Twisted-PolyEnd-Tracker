#!/usr/bin/env bash
# build_mono.sh <tree> <out> [flags]: the tree's own voices with mono_voices.cpp, on a computer (CE-003)
set -eu
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); d=$(mktemp -d); trap 'rm -rf "$d"' EXIT; cd "$1/core"
inc="-I$ROOT/tools/perf/dsp/host $(grep -m1 '^INCLUDES=' makefile | sed 's/^INCLUDES=//' | tr ' ' '\n' | grep '^-I' | sed 's|\${POLYUTIL_DIR}|../util|;s|\${POLYSYNTH_DIR}|../synth|' | tr '\n' ' ') -I../platforms/imx/source"
mkdir "$d/stub"; : > "$d/stub/mtAudioExport.h"
F="-w -std=gnu++20 -O2 -ffp-contract=off -fpermissive -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY -DFW_VER_MAJOR=1 -DFW_VER_MINOR=20 -DFW_VER_PATCH=1 -DFW_VER_BETA=255 -DTWISTED_HOST_TEST -include cassert -include cstring -include dspinst.h -Dstatic_assert(...)= ${3:-}"
printf 'asm(".macro cpsid x\\n.endm\\n.macro cpsie x\\n.endm");\n' > "$d/cps.h"
for f in libs/Audio/play_memory*.cpp libs/Audio/effect_envelope.cpp libs/Audio/{AudioStream,amplifier,analyze_rms,effect_bitDepth,filter_variable}.cpp AudioEngine/AudioVoice.cpp source/mtEnvelopeGenerator.cpp libs/ElapsedMillis/elapsedMillis.cpp source/util_math.cpp source/mtWavetableEnvelopes.cpp $(ls source/SdPaths.cpp 2>/dev/null) "$ROOT/tools/perf/mono/mono_voices.cpp"; do
  [[ -f $f ]] || continue; g++ $F -include "$d/cps.h" $inc -c "$f" -o "$d/$(basename "$f" .cpp).o" & done; wait
g++ -no-pie "$d"/*.o -o "$2"
