#!/bin/bash
# Twisted (OD-013): softclip_check.cpp from a source tree, built with the firmware's compiler and options, run on
# QEMU's Cortex-M7. Exit status 0 only if every block is bit-exact.
#   run_softclip.sh <tree root> <out file>
set -eu
TREE=$1; OUT=$2; HERE=$(cd "$(dirname "$0")" && pwd)
TC=${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}
B=$(mktemp -d)
COMMON="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG -D__NEWLIB__ -DPLATFORM_IMX -DFEATURE_SYNTH -DTWISTED_HOST_TEST ${TW_BENCH_DEFS:-}"
INC="-I$TREE/core/libs/Audio -I$TREE/synth/include -I$TREE/util/include -I$TREE/util/3rdparty"
"$TC/arm-none-eabi-g++" $COMMON -std=gnu++20 -includecstdint -fno-rtti -fno-exceptions $INC -c "$HERE/softclip_check.cpp" -o "$B/check.o"
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-g++" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -nostartfiles \
  -T "$HERE/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/check.elf"
STATUS=0
timeout 600 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 \
  -semihosting-config enable=on,target=native -kernel "$B/check.elf" > "$OUT" || STATUS=1
rm -rf "$B"
exit $STATUS
