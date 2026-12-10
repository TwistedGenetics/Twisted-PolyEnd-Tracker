#!/bin/bash
# Twisted: the audio graph's sample voice chains and master section (voice_bench.cpp) from a source tree, built with the firmware's
# compiler and options, run on QEMU's Cortex-M7.
#   run_voice.sh <tree root> <out file>   (TW_ARM_GCC: the compiler's bin directory)
set -eu
TREE=$1; OUT=$2; HERE=$(cd "$(dirname "$0")" && pwd)
TC=${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}
B=$(mktemp -d)
mkdir -p "$B/stub"
: > "$B/stub/mtAudioEngine.h"   # AudioStream.cpp includes these and uses nothing from them
: > "$B/stub/mtAudioExport.h"
C=$TREE/core
# the defines the tree's core/makefile gives every file (KINETISK selects the DSP instructions in dspinst.h)
DEFS=$(sed -n 's/^DEFINES+=\(-DAUDIO_PERFORMANCE.*\)$/\1/p' "$C/makefile")
COMMON="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG $DEFS -DPLATFORM_IMX -DFEATURE_SYNTH"
INC="-I$B/stub -I$C/include -I$C/config -I$C/source -I$C/synth -I$C/libs -I$C/libs/Audio -I$C/libs/ElapsedMillis -I$C/libs/Audio/utility -I$C/interface -I$C/effector -I$C/FileManager -I$C/Exporter -I$C/AudioEngine -I$C/libs/Audio/Polyverb -I$C/AudioEngine/ConstantValues -I$C/AudioEngine/MasterEnhancer -I$TREE/util/include -I$TREE/util/3rdparty -I$TREE/synth/include"
CXX="-std=gnu++20 -felide-constructors -includecstdint -fno-rtti -fno-exceptions"
for f in AudioStream mixer dspApplyGain effect_polyverb effect_shortDelay effect_limiter analyze_rms effect_bitDepth filter_variable amplifier mux; do
  "$TC/arm-none-eabi-g++" $COMMON $CXX $INC -c "$C/libs/Audio/$f.cpp" -o "$B/$f.o"
done
"$TC/arm-none-eabi-g++" $COMMON $CXX $INC -c "$C/AudioEngine/MixerAndFxs.cpp" -o "$B/MixerAndFxs.o"
"$TC/arm-none-eabi-g++" $COMMON $CXX $INC -DTW_VOICE_CASES=${TW_VOICE_CASES:-6} ${TW_VOICE_DEFS:-} -c "$HERE/voice_bench.cpp" -o "$B/bench.o"
"$TC/arm-none-eabi-g++" $COMMON $CXX $INC -c "$HERE/graph_stubs.cpp" -o "$B/stubs.o"
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/graph_stubs_c.c" -o "$B/stubs_c.o"
"$TC/arm-none-eabi-g++" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -nostartfiles \
  -T "$HERE/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/bench.elf"
timeout 3000 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 \
  -semihosting-config enable=on,target=native -kernel "$B/bench.elf" > "$OUT"
[[ -n "${TW_KEEP:-}" ]] && echo "kept: $B" >&2 || rm -rf "$B"
