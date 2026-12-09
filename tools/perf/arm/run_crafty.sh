#!/bin/bash
# Twisted: build CRAFTY from a source tree with the firmware's compiler and options, run it on QEMU's
# Cortex-M7 and print the per-case hashes and instruction counts.
#   run_crafty.sh <tree root> <out file>   (TW_ARM_GCC: the compiler's bin directory)
set -eu
TREE=$1; OUT=$2; HERE=$(cd "$(dirname "$0")" && pwd)
TC=${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}
B=$(mktemp -d)
F="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG -D__NEWLIB__ -DPLATFORM_IMX -DFEATURE_SYNTH -I$TREE/core/synth/crafty -I$TREE/core/include -I$TREE/core/config ${TW_BENCH_DEFS:-}"
for c in "$TREE"/core/libs/crafty/*.c; do "$TC/arm-none-eabi-gcc" $F ${TW_CRAFTY_OPTS:-} -c "$c" -o "$B/$(basename "$c" .c).o"; done
"$TC/arm-none-eabi-gcc" $F -c "$HERE/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-gcc" $F -I"$TREE/core/synth/crafty" -c "$HERE/crafty_bench.c" -o "$B/bench.o"
"$TC/arm-none-eabi-gcc" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -nostartfiles \
  -T "$HERE/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/bench.elf"
timeout 3000 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 \
  -semihosting-config enable=on,target=native -kernel "$B/bench.elf" > "$OUT"
rm -rf "$B"
