#!/usr/bin/env bash
# CE-009: run_engine_check.sh <folder with .psyn files>   TW_ARM_GCC: the compiler's bin folder
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); A="$ROOT/tools/perf/arm"; TC=$TW_ARM_GCC; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -ffunction-sections -specs=nano.specs -D__NEWLIB__ -DPLATFORM_IMX -DFEATURE_SYNTH -DFMT_HEADER_ONLY"
X="-std=gnu++20 -includecstdint -fno-rtti -fno-exceptions -I$B -I$ROOT/tools/psyn -I$ROOT/core/synth/psyn -I$ROOT/util/include -I$ROOT/util/3rdparty -I$ROOT/synth/include"
cp "$ROOT/core/synth/psyn/PsynEngine.cpp" "$B/engine.cpp"
for h in config.h fileManager.h interruptsControl.h mtSampleEditorEngine.h mtStructs.h cr_section_macros.h; do echo '#include "engine_stub.h"' > "$B/$h"; done
"$TC/arm-none-eabi-g++" $F $X -c "$B/engine.cpp" -o "$B/e.o"
"$TC/arm-none-eabi-g++" $F $X -c "$ROOT/core/synth/psyn/PsynImage.cpp" -o "$B/i.o"
"$TC/arm-none-eabi-g++" $F $X -c "$ROOT/core/synth/psyn/PluginGuard.cpp" -o "$B/g.o"
"$TC/arm-none-eabi-g++" $F $X -DTW_PSYN_TEST -c "$ROOT/core/synth/psyn/PluginFence.cpp" -o "$B/h.o"
"$TC/arm-none-eabi-g++" $F $X -includeengine_stub.h -c "$ROOT/core/synth/psyn/PluginCheck.cpp" -o "$B/c.o"
"$TC/arm-none-eabi-g++" $F $X -c "$ROOT/tools/psyn/engine_check.cpp" -o "$B/b.o"
"$TC/arm-none-eabi-gcc" $F -c "$A/startup.c" -o "$B/s.o"
STATUS=0
for p in "$1"/*.psyn; do
  printf '.section .rodata\n.global psyn_file\n.global psyn_file_end\n.balign 4\npsyn_file: .incbin "%s"\npsyn_file_end:\n' "$p" > "$B/f.s"
  "$TC/arm-none-eabi-gcc" $F -c "$B/f.s" -o "$B/f.o"
  "$TC/arm-none-eabi-g++" $F -specs=rdimon.specs -nostartfiles -u _printf_float -T "$A/link.ld" -Wl,--gc-sections "$B"/{b,c,e,g,h,i,s,f}.o -lm -o "$B/x.elf"
  echo "== $(basename "$p")"
  timeout 300 qemu-system-arm -machine mps2-an500 -global cortex-m7-arm-cpu.pmsav7-dregion=16 -nographic -monitor none -serial none -icount shift=0 -semihosting-config enable=on,target=native -kernel "$B/x.elf" || STATUS=1
done
exit $STATUS
