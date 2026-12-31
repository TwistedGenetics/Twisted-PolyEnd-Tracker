#!/usr/bin/env bash
# Twisted (TWP-F02, TWP-074): the CRAFTY bank tests on the host.
#   tools/crafty_library/run_bank_tests.sh
# bank_test (the firmware's bank and wavetable-file code), the library presets' recall, the desktop validator on
# the same banks, and the reader of 9254890 (version 1 only): it must read version 1 as before and refuse version 2.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd); T="$ROOT/tools/crafty_library"; OLD=9254890
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
"$T/build.sh" "$W/bin"
LIB="$T/library/Banks"
"$W/bin/bank_test" "$LIB" "$W/card"
"$W/bin/recall_test" "$LIB"/*.crbank
"$W/bin/part_test" "$W/part"
U="$W/card/Crafty/Banks"; TAB="$W/card/Crafty/Wavetables"
python3 "$T/bank_check.py" "$LIB"
python3 "$T/bank_check.py" "--wavetables=$TAB" "$U/User/My Presets.crbank"
python3 "$T/bank_check.py" "$W/card/v1.crbank"
rm "$TAB/Pads/Air.wav"
if python3 "$T/bank_check.py" "--wavetables=$TAB" "$U/User/My Presets.crbank" > "$W/out"; then echo "FAIL: a missing wavetable passed"; exit 1; fi
grep -c "wavetable not found: Pads/Air.wav" "$W/out"
# the old reader
C="$ROOT/core"; mkdir "$W/old"
for f in CraftyBanks.cpp CraftyBanks.h; do git -C "$ROOT" show "$OLD:core/synth/engines/$f" > "$W/old/$f"; done
sed '/#include "CraftyTable/d; /^\/\/ a card with these wavetables/,/^int main/{/^int main/!d}' "$T/bank_test.cpp" > "$W/old/base.cpp"
python3 - "$W/old/base.cpp" "$W/old/old_test.cpp" <<'PY'
import sys
s = open(sys.argv[1]).read()
s = s[:s.index('int main(')]
s += """int main(int, char** a)
{
    MockFs fs(a[1]);
    Header h; Entry e{}; cr_patch_init(&e.patch, "OLD");
    EXPECT(check(&fs, "/v1.crbank", &h) == Status::kOk && h.count == 1, "version 1 reads");
    EXPECT(append(&fs, "/v1.crbank", "x", e, 3) == Status::kOk && check(&fs, "/v1.crbank", &h) == Status::kOk && h.count == 2, "version 1 appends");
    const std::string p = std::string(a[1]) + kMyPresets;
    const auto before = slurp(p);
    char names[4][13];
    EXPECT(check(&fs, kMyPresets, nullptr) == Status::kBadHeader, "version 2 is refused");
    EXPECT(readEntry(&fs, kMyPresets, 0, e) == Status::kBadHeader, "no preset of it reads");
    EXPECT(readNames(&fs, kMyPresets, 0, 4, names) == 0, "no name of it reads");
    recover(&fs, kMyPresets);
    EXPECT(append(&fs, kMyPresets, "My Presets", e, 3) == Status::kBadHeader && slurp(p) == before, "it is not written over");
    std::printf(g_fail ? "9254890's reader: %d FAILED\\n" : "9254890's reader: version 1 as before, version 2 refused and left alone: PASSED\\n", g_fail);
    return g_fail ? 1 : 0;
}
"""
open(sys.argv[2], 'w').write(s)
PY
F="-O2 -w -DFEATURE_SYNTH -DTWISTED_HOST_TEST -I$W/old -I$T -I$C/synth/crafty -I$C/synth -I$C/include -I$C/config"
O=(); for c in "$C"/synth/crafty/*.c; do gcc $F -c "$c" -o "$W/old/$(basename "$c").o"; O+=("$W/old/$(basename "$c").o"); done
g++ -std=gnu++20 $F "$W/old/old_test.cpp" "$W/old/CraftyBanks.cpp" "${O[@]}" -lm -o "$W/old/old_test"
"$W/old/old_test" "$W/card"
# the wavetable browser, and the waves of a file against v1.22.0's loader (TG-111)
"$W/bin/browser_test" "$W/browser"
mkdir -p "$W/screen/Crafty/Banks/Library"; cp "$LIB"/*.crbank "$W/screen/Crafty/Banks/Library/"
"$W/bin/library_ui_test" "$W/screen"
REL=33a6eb68; mkdir "$W/rel" "$W/waves"
for f in CraftySynthVoice.cpp CraftySynthVoice.h CraftyTables.h CraftyUser.h CraftyDc.h CraftyPatchModel.h; do git -C "$ROOT" show "$REL:core/synth/engines/$f" > "$W/rel/$f"; done
V="-w -O2 -ffp-contract=off -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX -I$C/include -I$C/config -I$C/source -I$C/synth -I$C/synth/crafty -I$C/libs -I$C/libs/crafty -I$ROOT/util/include -I$ROOT/util/3rdparty -I$ROOT/synth/include -I$ROOT/tools/crafty_library"
for c in "$C"/synth/crafty/*.c; do gcc $V -c "$c" -o "$W/waves/$(basename "$c").o"; done
g++ -std=gnu++20 $V -c "$ROOT/tools/perf/dsp/crafty_host_stub.cpp" -o "$W/waves/stub.o"
for v in "rel $W/rel" "new $C/synth/engines"; do
  set -- $v
  g++ -std=gnu++20 $V "-I$2" "-DVOICE=\"$2/CraftySynthVoice.cpp\"" -ffunction-sections -Wl,--gc-sections,--unresolved-symbols=ignore-all "$T/wave_test.cpp" "$W"/waves/*.o -lm -o "$W/$1.waves"
  "$W/$1.waves" "$W/waves" > "$W/$1.txt"
done
cmp "$W/rel.txt" "$W/new.txt"
echo "the waves of every file are those of v1.22.0"
echo "crafty bank tests: all passed"
