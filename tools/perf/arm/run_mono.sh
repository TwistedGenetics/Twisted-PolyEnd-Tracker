#!/bin/bash
# Twisted (CE-003): whole sample voices (mono/mono_voices.cpp) from a source tree, built with the firmware's
# compiler and options, run on QEMU's Cortex-M7.
#   run_mono.sh <tree root> <out file>   (TW_ARM_GCC: the compiler's bin directory)
set -eu
TREE=$1; OUT=$2; HERE=$(cd "$(dirname "$0")" && pwd)
TC=${TW_ARM_GCC:-/home/claude/armtc/xpack-arm-none-eabi-gcc-10.3.1-2.3/bin}
B=$(mktemp -d)
mkdir -p "$B/stub"
echo 'extern unsigned char isBlockedInstrument[];' > "$B/stub/mtAudioEngine.h"
: > "$B/stub/mtAudioExport.h"
C=$TREE/core
# the defines the tree's core/makefile gives every file (KINETISK selects the DSP instructions in dspinst.h)
DEFS=$(sed -n 's/^DEFINES+=\(-DAUDIO_PERFORMANCE.*\)$/\1/p' "$C/makefile")
COMMON="-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfp16-format=ieee -mfloat-abi=hard -mthumb -O2 -g -fno-common -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -specs=nano.specs -DNDEBUG $DEFS -DPLATFORM_IMX -DFEATURE_SYNTH -DFW_VER_MAJOR=1 -DFW_VER_MINOR=20 -DFW_VER_PATCH=1 -DFW_VER_BETA=255"
INC="-I$B/stub -I$C/include -I$C/config -I$C/source -I$C/synth -I$C/libs -I$C/libs/Audio -I$C/libs/ElapsedMillis -I$C/libs/Audio/utility -I$C/interface -I$C/effector -I$C/FileManager -I$C/Exporter -I$C/AudioEngine -I$C/libs/Audio/Polyverb -I$C/AudioEngine/ConstantValues -I$C/AudioEngine/MasterEnhancer -I$TREE/util/include -I$TREE/util/3rdparty -I$TREE/synth/include"
CXX="-std=gnu++20 -felide-constructors -includecstdint -fno-rtti -fno-exceptions"
for f in AudioStream dspApplyGain analyze_rms effect_bitDepth filter_variable amplifier $(cd "$C/libs/Audio" && ls play_memory*.cpp | sed "s/.cpp//") effect_envelope; do
  "$TC/arm-none-eabi-g++" $COMMON $CXX $INC -c "$C/libs/Audio/$f.cpp" -o "$B/$f.o"
done
for f in AudioEngine/AudioVoice source/mtEnvelopeGenerator source/util_math source/mtWavetableEnvelopes source/SdPaths libs/ElapsedMillis/elapsedMillis; do
  [[ -f "$C/$f.cpp" ]] && "$TC/arm-none-eabi-g++" $COMMON $CXX $INC -DFMT_HEADER_ONLY -c "$C/$f.cpp" -o "$B/$(basename $f).o"
done
"$TC/arm-none-eabi-g++" $COMMON $CXX $INC -fpermissive -w -DTW_ARM -DVOICES=8 ${TW_MONO_DEFS:-} -c "$HERE/../mono/mono_voices.cpp" -o "$B/bench.o"
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/startup.c" -o "$B/startup.o"
"$TC/arm-none-eabi-gcc" $COMMON -c "$HERE/graph_stubs_c.c" -o "$B/stubs_c.o"
"$TC/arm-none-eabi-g++" -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -specs=nano.specs -specs=rdimon.specs -nostartfiles \
  -T "$HERE/link.ld" -Wl,--gc-sections "$B"/*.o -lm -o "$B/bench.elf"
timeout 3000 qemu-system-arm -machine mps2-an500 -nographic -monitor none -serial none -icount shift=0 \
  -semihosting-config enable=on,target=native -kernel "$B/bench.elf" > "$OUT"
[[ -n "${TW_KEEP:-}" ]] && echo "kept: $B" >&2 || rm -rf "$B"
