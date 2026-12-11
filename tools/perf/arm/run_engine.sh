#!/bin/bash
# Twisted: one Twisted engine from a source tree, built with the firmware's compiler and options (the
# engine file with -fno-math-errno when the tree's core/makefile lists it), run on QEMU's Cortex-M7.
#   run_engine.sh <tree root> <engine file, e.g. JunoSynthVoice.cpp> <create function> <out file>
set -eu
TREE=$1; FILE=$2; CREATE=$3; OUT=$4; HERE=$(cd "$(dirname "$0")" && pwd)
TC=${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}
B=$(mktemp -d)
HDR="${FILE%.cpp}.h"
COMMON="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG -D__NEWLIB__ -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY -DTWISTED_HOST_TEST"
INC="-I$TREE/core/include -I$TREE/core/config -I$TREE/core/source -I$TREE/core/synth -I$TREE/core/synth/engines -I$TREE/core/libs -I$TREE/util/include -I$TREE/util/3rdparty -I$TREE/synth/include"
CXX="-std=gnu++20 -felide-constructors -includecstdint -fno-rtti -fno-exceptions"
EXTRA=""
if [[ "${TW_NO_NOERRNO:-0}" != 1 ]] && grep -q "^TW_NOERRNO_FILES.*$FILE" "$TREE/core/makefile" 2>/dev/null; then EXTRA="-fno-math-errno"; fi
"$TC/arm-none-eabi-g++" $COMMON $CXX $INC $EXTRA ${TW_ENGINE_OPTS:-} -c "$TREE/core/synth/engines/$FILE" -o "$B/engine.o"
"$TC/arm-none-eabi-g++" $COMMON $CXX $INC "-DENGINE_HEADER=\"$HDR\"" -DENGINE_CREATE="$CREATE" -DTW_CASES=${TW_CASES:-120} -c "${TW_BENCH_SRC:-$HERE/engine_bench.cpp}" -o "$B/bench.o"
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-g++" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -nostartfiles \
  -T "$HERE/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/bench.elf"
echo "engine build options: ${EXTRA:-none} ${TW_ENGINE_OPTS:-}" > "$OUT"
timeout 3000 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 \
  -semihosting-config enable=on,target=native -kernel "$B/bench.elf" >> "$OUT"
rm -rf "$B"
