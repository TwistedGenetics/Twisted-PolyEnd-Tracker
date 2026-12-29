#!/usr/bin/env bash
# The built-in stock engines on random settings. TW_ARM_GCC: the compiler's bin folder
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); A="$ROOT/tools/perf/arm"; TC=$TW_ARM_GCC; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -ffunction-sections -specs=nano.specs -D__NEWLIB__ -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY"
X="-std=gnu++20 -includecstdint -fno-rtti -fno-exceptions -I$ROOT/tools/psyn -I$ROOT/core/synth/psyn -I$ROOT/util/include -I$ROOT/util/3rdparty -I$ROOT/synth/include"
"$TC/arm-none-eabi-g++" $F $X -c "$ROOT/core/synth/psyn/PluginGuard.cpp" -o "$B/g.o"
"$TC/arm-none-eabi-gcc" $F -c "$A/startup.c" -o "$B/s.o"
for e in createVASynth createFMSynth createSimpleAnalogSynth createFatAnalogSynth createShapingSynth createDrumSynth; do
  "$TC/arm-none-eabi-g++" $F $X -DSTOCK=$e -c "$ROOT/tools/psyn/stock_check.cpp" -o "$B/b.o"
  "$TC/arm-none-eabi-g++" $F -specs=rdimon.specs -nostartfiles -u _printf_float -T "$A/link.ld" -Wl,--gc-sections "$B"/{b,g,s}.o -Wl,--start-group "$ROOT"/synth/lib/*.a -lm -lc -Wl,--end-group -o "$B/x.elf"
  printf '%s: ' $e
  timeout 200 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 -semihosting-config enable=on,target=native -kernel "$B/x.elf" || echo "exit $?"
done
