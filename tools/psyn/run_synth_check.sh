#!/usr/bin/env bash
# CE-009: run_synth_check.sh <A.psyn> <B.psyn>   two different plugins. TW_ARM_GCC: the compiler's bin folder
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd); A="$ROOT/tools/perf/arm"; TC=$TW_ARM_GCC; B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
F="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -ffunction-sections -specs=nano.specs -D__NEWLIB__ -DPLATFORM_IMX -DTRACKER_PLUS -DFEATURE_SYNTH -DFMT_HEADER_ONLY"
X="-std=gnu++20 -includecstdint -fno-rtti -fno-exceptions -I$B -I$ROOT/tools/psyn -I$ROOT/core/synth/psyn -I$ROOT/util/include -I$ROOT/util/3rdparty -I$ROOT/synth/include"
mkdir "$B/psyn" "$B/fileManager"; cp "$ROOT"/core/synth/{Synth,FileSystemAdapter,MidiAdapter}.{cpp,h} "$ROOT"/core/synth/psyn/PsynEngine.cpp "$ROOT"/core/synth/psyn/PluginParts.cpp "$ROOT"/core/source/SdPaths.cpp "$ROOT"/core/interface/fileManager/FileRecovery.cpp "$ROOT"/core/include/{Platform,SdPaths}.h "$ROOT"/core/config/config.h "$ROOT"/core/source/util_string.* "$B/"
cp "$ROOT"/core/synth/psyn/*.h "$B/psyn/"; cp "$ROOT"/core/interface/fileManager/FileRecovery.h "$B/fileManager/"; cp "$ROOT"/core/interface/fileManager/FileRecovery.h "$B/"
for h in fileManager.h interruptsControl.h mtSampleEditorEngine.h mtStructs.h cr_section_macros.h AudioStream.h fileTransfer.h; do echo '#include "synth_stub.h"' > "$B/$h"; done
printf '#pragma once\nnamespace auto_backup_service { inline void changed() {} inline void saved() {} inline void touched() {} }\n' > "$B/AutoBackupService.h"
printf '#pragma once\nnamespace project_sounds_service { inline void opened() {} inline void changed() {} inline void beforePatch() {} }\n' > "$B/ProjectSoundsService.h"
for h in util.h util_math.h; do f=$(find "$ROOT/core" "$ROOT/util" -name $h | head -1); cp "$f" "$B/"; done
python3 "$ROOT/tools/psyn/rest_of.py" "$B/Platform.h" FileSystem "$ROOT/tools/psyn/synth_stub.h" > "$B/card_rest.h"
python3 "$ROOT/tools/psyn/rest_of.py" "$B/Platform.h" Platform "$ROOT/tools/psyn/synth_check.cpp" > "$B/platform_rest.h"
O=""; for c in Synth FileSystemAdapter MidiAdapter PsynEngine PluginParts SdPaths FileRecovery util_string; do "$TC/arm-none-eabi-g++" $F $X -c "$B/$c.cpp" -o "$B/$c.o"; O="$O $B/$c.o"; done
for c in PsynImage PluginGuard PluginFence PluginCheck; do "$TC/arm-none-eabi-g++" $F $X -c "$ROOT/core/synth/psyn/$c.cpp" -o "$B/$c.o"; O="$O $B/$c.o"; done
"$TC/arm-none-eabi-g++" $F $X -c "$ROOT/tools/psyn/synth_check.cpp" -o "$B/b.o"; "$TC/arm-none-eabi-gcc" $F -c "$A/startup.c" -o "$B/s.o"
printf '.section .rodata\n.global psyn_a\n.global psyn_a_end\n.global psyn_b\n.global psyn_b_end\n.balign 4\npsyn_a: .incbin "%s"\npsyn_a_end:\n.balign 4\npsyn_b: .incbin "%s"\npsyn_b_end:\n' "$1" "$2" > "$B/f.s"; "$TC/arm-none-eabi-gcc" $F -c "$B/f.s" -o "$B/f.o"
"$TC/arm-none-eabi-g++" $F -specs=rdimon.specs -nostartfiles -u _printf_float -T "$A/link.ld" -Wl,--gc-sections "$B"/{b,s,f}.o $O -Wl,--start-group "$ROOT"/synth/lib/*.a -lm -lc -Wl,--end-group -o "$B/x.elf"
timeout 200 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 -semihosting-config enable=on,target=native -kernel "$B/x.elf"
