#!/usr/bin/env bash
# run_display.sh <tree> <out> [flags]: display_sim.cpp with the tree's own display code, the firmware's compiler, QEMU's Cortex-M7
#   flags: -DDISPLAY_C for a tree with display lists built in the processor, -DBACKGROUND for commands sent by DMA
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../.." && pwd); TREE=$(realpath "$1"); OUT=$2; FLAGS=${3:-}; TC=${TW_ARM_GCC:?}; C=$TREE/core; B=$(mktemp -d); [[ -n "${TW_KEEP:-}" ]] && B=$TW_KEEP && mkdir -p "$B" || trap 'rm -rf "$B"' EXIT
DEFS=$(sed -n 's/^DEFINES+=\(-DAUDIO_PERFORMANCE.*\)$/\1/p' "$C/makefile")
COMMON="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG $DEFS -DPLATFORM_IMX -DFEATURE_SYNTH -DFW_VER_MAJOR=1 -DFW_VER_MINOR=20 -DFW_VER_PATCH=1 -DFW_VER_BETA=255"
INC=$(grep -m1 '^INCLUDES=' "$C/makefile" | sed 's/^INCLUDES=//' | tr ' ' '\n' | grep '^-I' | sed "s|\${POLYUTIL_DIR}|$TREE/util|;s|\${POLYSYNTH_DIR}|$TREE/synth|;s|-I\./|-I$C/|" | tr '\n' ' ')
CXX="-std=gnu++20 -felide-constructors -fno-rtti -fno-exceptions -fpermissive -w -Wno-psabi -DFMT_HEADER_ONLY -include cstdint -include cstring"
D=$C/libs/NewDisplay; LIST=$C/libs/FT812/DisplayList.cpp; [[ -f $LIST ]] || LIST=$ROOT/core/libs/FT812/DisplayList.cpp
FILES="$HERE/display_sim.cpp $HERE/sim_stubs.cpp $LIST $C/libs/FT812/FT812.cpp $(ls $D/*.cpp | grep -vE 'stream.cpp|snapshots.cpp|imageProcessing.cpp|arrangement.cpp') $(ls $C/libs/images/*.cpp $C/libs/fonts/*.cpp 2>/dev/null) $C/source/util_math.cpp $C/source/Themes.cpp"
: > "$OUT"
for f in $FILES; do "$TC/arm-none-eabi-g++" $COMMON $CXX $FLAGS $INC -I$ROOT/core/libs/FT812 -c "$f" -o "$B/$(basename "$f" .cpp).o" & while (( $(jobs -r | wc -l) > 5 )); do wait -n; done; done; wait
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/../arm/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-g++" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -u _printf_float -nostartfiles -T "$HERE/../arm/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/sim.elf"
timeout 3000 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 -semihosting-config enable=on,target=native -kernel "$B/sim.elf" > "$OUT" || { echo "stopped: $?" >> "$OUT"; exit 1; }
