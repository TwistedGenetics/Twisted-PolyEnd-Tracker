#!/usr/bin/env bash
# CE-009: what each .psyn plugin takes at run time, on the firmware's compiler and an emulated Cortex-M7.
# run_cost.sh <folder with .psyn files>   TW_ARM_GCC: the compiler's bin folder
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); A="$ROOT/tools/perf/arm"; TC=$TW_ARM_GCC; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -O2 -g -ffunction-sections -specs=nano.specs"
"$TC/arm-none-eabi-g++" $F -std=gnu++20 -fno-rtti -fno-exceptions -DTW_CASES=${TW_CASES:-6} -I"$ROOT/core/synth/psyn" -c "$ROOT/tools/psyn/cost_bench.cpp" -o "$B/b.o"
"$TC/arm-none-eabi-g++" $F -std=gnu++20 -fno-rtti -fno-exceptions -Wall -Wextra -c "$ROOT/core/synth/psyn/PsynImage.cpp" -o "$B/i.o"
"$TC/arm-none-eabi-gcc" $F -c "$A/startup.c" -o "$B/s.o"
for p in "$1"/*.psyn; do
  printf '.section .rodata\n.global psyn_file\n.global psyn_file_end\n.balign 4\npsyn_file: .incbin "%s"\npsyn_file_end:\n' "$p" > "$B/f.s"
  "$TC/arm-none-eabi-gcc" $F -c "$B/f.s" -o "$B/f.o"
  "$TC/arm-none-eabi-g++" $F -specs=rdimon.specs -nostartfiles -u _printf_float -T "$A/link.ld" -Wl,--gc-sections "$B"/{b,i,s,f}.o -lm -o "$B/x.elf"
  printf '%s: ' "$(basename "$p" .psyn)"
  timeout ${TW_TIME:-120} qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 -semihosting-config enable=on,target=native -kernel "$B/x.elf" || echo "exit $?"
done
