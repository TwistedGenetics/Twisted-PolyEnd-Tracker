#!/bin/bash
# Twisted (TWP-F02): crafty_cost.c on QEMU's Cortex-M7, built from a tree with the firmware's compiler and options.
#   tools/crafty_library/run_cost.sh <patches.bin> <note> <out file>   (TW_ARM_GCC: the compiler's bin directory)
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); ARM="$ROOT/tools/perf/arm"
TC=${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG -D__NEWLIB__ -DPLATFORM_IMX -DFEATURE_SYNTH -I$ROOT/core/synth/crafty -I$ROOT/core/include -I$ROOT/core/config"
for c in "$ROOT"/core/libs/crafty/*.c; do "$TC/arm-none-eabi-gcc" $F -c "$c" -o "$B/$(basename "$c" .c).o"; done
"$TC/arm-none-eabi-gcc" $F -c "$ARM/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-gcc" $F -DCOST_NOTE="$2" -c "$ROOT/tools/crafty_library/crafty_cost.c" -o "$B/cost.o"
"$TC/arm-none-eabi-gcc" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -nostartfiles \
  -T "$ARM/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/cost.elf"
cp "$1" "$B/patches.bin"
( cd "$B" && timeout 7000 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 \
  -semihosting-config enable=on,target=native -kernel cost.elf ) | head -c 1000000 > "$3"
