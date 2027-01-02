#!/usr/bin/env bash
# Twisted Performance Recovery Programme - mandatory host tests (review 06, item 5).
# Every test here must pass, or this script exits non-zero and the CI workflow fails:
# no firmware artifact and no hardware package is published from a build whose tests failed.
# A test that cannot be built or run counts as failed.
#
#   tools/perf/mandatory_tests.sh        (from the repository root)
#
# TW_SELFTEST_BREAK=<profiler|runner|crash|audit|sha|playback|dsp|heap|arm|seqclock> makes that one test fail on
# purpose, to prove that a failure reaches the workflow conclusion. Never set otherwise.
set -u
OUT=build/reports
mkdir -p "$OUT"
LOG="$OUT/mandatory_tests.txt"
SUMMARY="$OUT/mandatory_tests_summary.txt"
: > "$LOG"; : > "$SUMMARY"
BREAK="${TW_SELFTEST_BREAK:-}"
FAILED=0
TOTAL=0

brk() { [[ "$BREAK" == "$1" ]] && echo "-DTW_SELFTEST_BREAK=1"; }

run() { # name command...
  local name="$1"; shift
  TOTAL=$((TOTAL + 1))
  echo "[$name]" >> "$LOG"
  "$@" >> "$LOG" 2>&1
  local rc=$?
  echo "exit status: $rc" >> "$LOG"
  if [[ $rc -eq 0 ]]; then
    echo "PASS  $name" >> "$SUMMARY"
  else
    echo "FAIL  $name (exit status $rc)" >> "$SUMMARY"
    FAILED=$((FAILED + 1))
  fi
}

command -v g++ >/dev/null || { echo "FAIL  no host compiler: mandatory tests NOT RUN" | tee -a "$SUMMARY"; FAILED=1; }

INC="-I./include -I./config -I./source -I./synth -I./libs -I./libs/Audio -I./libs/Audio/utility -I./interface -I./FileManager -I./AudioEngine -I../util/include -I../util/3rdparty -I../synth/include -I../platforms/imx/source"
PFLAGS="-std=gnu++20 -Wall -Wextra -Wno-deprecated-declarations -pthread -DPLATFORM_IMX -DTW_PROFILER_NO_STACK_SCAN -DTW_PROFILER_TEST_HOOK=twTestHook -DTW_PROFILER_TEST_READ_HOOK=twTestReadHook -DFW_VER_MAJOR=0 -DFW_VER_MINOR=0 -DFW_VER_PATCH=0"
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
export ASAN_OPTIONS=detect_leaks=0
echo 'extern "C" { void _vStackTop(void){} void _vStackBase(void){} }' > /tmp/tw_stk.cpp

profiler_test() { # defines opt...
  local d="$1"; shift
  rm -f /tmp/tw_tp
  ( cd core && g++ $PFLAGS "$@" $d $(brk profiler) $INC source/Profiler.cpp ../tools/perf/test_profiler.cpp /tmp/tw_stk.cpp -o /tmp/tw_tp ) \
    && TW_PERF_DUMP=/tmp/tw_perf_sample.txt /tmp/tw_tp
}
run "profiler, release flags, -O2" profiler_test "" -O2
run "profiler, release flags, sanitizers" profiler_test "" $SAN
run "profiler, TWISTED_PERF, -O2" profiler_test "-DTWISTED_PERF=1" -O2
run "profiler, TWISTED_PERF, sanitizers" profiler_test "-DTWISTED_PERF=1" $SAN

analysis_tool() { python3 tools/perf/analyze_perf.py /tmp/tw_perf_sample.txt --out /tmp/tw_perf_summary; }
run "analysis tool on the formatter's own output" analysis_tool

sha_test() {
  rm -f /tmp/tw_sha
  printf '#include "TwistedSha256.h"\n#include <cstdio>\nint main(int,char**v){FILE*f=fopen(v[1],"rb");TwSha256 s;unsigned char b[5000];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.update(b,n);char h[65];s.finishHex(h);puts(h);return 0;}\n' > /tmp/tw_sha.cpp
  g++ -std=c++17 -O2 -Icore/source /tmp/tw_sha.cpp -o /tmp/tw_sha || return 1
  local bad=0 f want
  for f in core/source/Profiler.cpp /dev/null tools/perf/bench/REFERENCE_MANIFEST.sha256; do
    want=$(sha256sum "$f" | cut -d' ' -f1)
    [[ "$BREAK" == "sha" ]] && want="deliberately-wrong"
    if [[ "$(/tmp/tw_sha "$f")" == "$want" ]]; then echo "sha256 match: $f"; else echo "sha256 MISMATCH: $f"; bad=1; fi
  done
  return $bad
}
[[ -f core/source/TwistedSha256.h ]] && run "on-unit SHA-256 against sha256sum" sha_test

runner_test() {
  rm -f /tmp/tw_tbr
  ( cd core && g++ -std=gnu++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -DTWISTED_BENCH_HOST_TEST $(brk runner) -I./source \
      source/TwistedBenchCore.cpp ../tools/perf/test_bench_runner.cpp -o /tmp/tw_tbr ) && /tmp/tw_tbr
}
[[ -f core/source/TwistedBenchCore.cpp ]] && run "benchmark runner state machine (mock card and firmware)" runner_test

heap_walk_test() {
  rm -f /tmp/tw_hw
  g++ -std=gnu++20 -Wall -Wextra $SAN $(brk heap) -Icore/include tools/perf/test_heap_walk.cpp -o /tmp/tw_hw && /tmp/tw_hw
}
[[ -f tools/perf/test_heap_walk.cpp ]] && run "checked heap walk (TWP-067)" heap_walk_test

crash_test() { # defines
  rm -f /tmp/tw_ct
  g++ -std=gnu++20 -Wall -Wextra -Wno-deprecated-declarations $SAN -DTWISTED_HOST_TEST $1 $(brk crash) -Itools/perf/stubs \
    platforms/imx/source/TwistedCrash.cpp tools/perf/test_crash_trace.cpp -o /tmp/tw_ct && /tmp/tw_ct
}
if [[ -f tools/perf/test_crash_trace.cpp ]]; then
  run "crash recorder and boot trace, TWISTED_BOOT_TRACE" crash_test "-DTWISTED_BOOT_TRACE=1"
  run "crash recorder, no boot trace" crash_test ""
fi

[[ -f tools/perf/test_startup_audit.py ]] && run "start-up audit self-test" python3 tools/perf/test_startup_audit.py

loopback() { python3 tools/perf/analyze_loopback.py --self-test; }
[[ -f tools/perf/analyze_loopback.py ]] && run "loopback analyser self-test" loopback

playback_test() {
  rm -f /tmp/tw_tpm
  g++ -std=gnu++20 -O2 $(brk playback) tools/perf/test_playback_math.cpp -o /tmp/tw_tpm && ( cd core && /tmp/tw_tpm )
}
[[ -f tools/perf/test_playback_math.cpp ]] && run "sample-playback arithmetic candidates" playback_test

granular_index_test() {
  rm -f /tmp/tw_gi
  g++ -std=gnu++20 -O2 $(brk granindex) tools/perf/test_granular_index.cpp -o /tmp/tw_gi && /tmp/tw_gi
}
[[ -f tools/perf/test_granular_index.cpp ]] && run "granular envelope index: exact form against the division, every input" granular_index_test

sample_test() { bash tools/perf/dsp/run_sample_checks.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/sample_equivalence.txt"; }
[[ -f tools/perf/dsp/run_sample_checks.sh ]] && run "sample player: baseline against candidate, sample for sample" sample_test

lround_test() {
  rm -f /tmp/tw_lr
  g++ -std=gnu++20 -O2 $(brk lround) tools/perf/test_lround_equiv.cpp -o /tmp/tw_lr && /tmp/tw_lr
}
[[ -f tools/perf/test_lround_equiv.cpp ]] && run "lroundf: library routine against the inline instruction, every float value" lround_test

# Milestone 1 (approved 29 Dec): effects as SD-card plugins, clean-up tools, Break Lab, Song Mode handover
host_test() { # source
  rm -f /tmp/tw_ht
  g++ -std=c++20 -O2 -Wall -Wextra $SAN -include cstring -include algorithm "$1" -o /tmp/tw_ht && /tmp/tw_ht
}
effects_test() { python3 tools/fx/test_effects.py; }
[[ -f tools/fx/test_akaizer_editor.py ]] && run "Sample Editor Akaizer: what the live play mode plays, each side by itself (TWP-085)" python3 tools/fx/test_akaizer_editor.py
[[ -f tools/fx/test_effects.py ]] && run "sample effects: vintage samplers, 8 and 12 bit, Analog Kick only changed in its last 5 ms (TG-034, 037 to 039)" effects_test
[[ -f tools/perf/stereo/run_stereo.sh ]] && run "stereo starts (D6): 70 song cases sample for sample as before, pads and MIDI never late" bash tools/perf/stereo/run_stereo.sh
[[ -f tools/perf/stereo/test_audio_hold.py ]] && run "stereo starts (D6): the audio interrupt stays off until both sides have started" python3 tools/perf/stereo/test_audio_hold.py
[[ -f tools/perf/mono/compare_mono.sh ]] && run "sample voices: mono worked out once, sound as before (CE-003); streamed stereo treated alike (TWP-084)" bash tools/perf/mono/compare_mono.sh 2dc59f37
[[ -f tools/fx/test_sample_tools.cpp ]] && run "sample clean-up tools (TG-064, 066 to 068)" host_test tools/fx/test_sample_tools.cpp
[[ -f tools/fx/test_break_lab.py ]] && run "Break Lab screen against stand-ins: buttons, saving, pattern, card errors, random use" python3 tools/fx/test_break_lab.py
[[ -f tools/fx/test_auto_slice.py ]] && run "Auto Slice of a streamed sample: same slices, no use of the edit buffers (TWP-081)" python3 tools/fx/test_auto_slice.py
[[ -f tools/fx/test_file_ops.py ]] && run "file manager: copy, move, delete on a card that fails, fills up or is cancelled (CE-026 to 028)" python3 tools/fx/test_file_ops.py
[[ -f tools/fx/test_file_powercut.py ]] && run "file manager: the power goes after every sector written, FAT32 and exFAT, and again during the next start (CE-026 to 030)" python3 tools/fx/test_file_powercut.py
[[ -f tools/fx/test_file_powercut.py ]] && run "Back Up Project: any amount of free space, a failing card, a thousand backups (TG-005)" python3 tools/fx/test_file_powercut.py --backup
[[ -f tools/fx/test_file_screen.py ]] && run "file manager screen: real engine and card library, buttons at random (CE-025)" python3 tools/fx/test_file_screen.py --slow
[[ -f tools/fx/test_system_folder.py ]] && run "System folder migration: there and back, power cuts, conflicts, Cancel, full card (CE-023, 024)" python3 tools/fx/test_system_folder.py
[[ -f tools/perf/test_card_folder.py ]] && run "SD card: a power cut while a file is written leaves its folder readable (TWP-083)" python3 tools/perf/test_card_folder.py
[[ -f tools/fx/test_card_files.py ]] && run "presets, second samples and .pti files on a card that fails (CE-041, 043, 046, 050)" python3 tools/fx/test_card_files.py
[[ -f tools/fx/test_info_viewer.py ]] && run "text viewer: files, scrolling, text pictures, 20,000 damaged files (CE-031)" python3 tools/fx/test_info_viewer.py
[[ -f tools/fx/test_wav_normalise.cpp ]] && run "batch normalisation: 8 to 32 bit, loop points kept, damaged files, full card (TG-065)" host_test tools/fx/test_wav_normalise.cpp
[[ -f tools/fx/test_slice_shape.cpp ]] && run "Break Lab: stretch, length, pitch, filter, bits and envelope of single hits (TG-155, 018, 020)" host_test tools/fx/test_slice_shape.cpp
[[ -f tools/fx/test_break_drums.cpp ]] && run "Break Lab: which drum a slice is, break patterns (TG-014, 030)" host_test tools/fx/test_break_drums.cpp
[[ -f tools/fx/test_root_finder.cpp ]] && run "The note of a sample (TG-043)" host_test tools/fx/test_root_finder.cpp
[[ -f tools/fx/test_break_core.cpp ]] && run "Break Lab: hits, grid, locks, rendering, tempo, pattern (TG-011 to 028, 044)" host_test tools/fx/test_break_core.cpp
[[ -f tools/fx/test_more_slices.py ]] && run "slices 49 to 64: saving, copies, power cuts, older firmware, damage, exports (TG-013)" python3 tools/fx/test_more_slices.py
[[ -f tools/song/test_handover.cpp ]] && run "Song Mode handover (D2): 2,000 random songs, late loads, read failures" host_test tools/song/test_handover.cpp

song_test() { # source flag
  rm -f /tmp/tw_song
  bash tools/song/build_seq.sh . /tmp/tw_song "$1" "$2" && /tmp/tw_song
}
[[ -f tools/song/compare_seq.py ]] && run "sequencer: 3,000 random projects note for note as Milestone 3 (TG-069)" python3 tools/song/compare_seq.py 80ecf07f 3000
[[ -f tools/song/test_max_tracks.py ]] && run "projects with 4, 8 or 12 tracks: hidden tracks are silent (CE-047)" python3 tools/song/test_max_tracks.py
[[ -f tools/song/test_pattern_tools.cpp ]] && run "pattern tools, track lengths and song sections, heard through the real sequencer (TG-022, 023, 069 to 077, 079 to 082, 085, 093, 094)" song_test tools/song/test_pattern_tools.cpp -DREAL_SONG
pattern_history_test() {
  rm -f /tmp/tw_ph
  g++ -std=gnu++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Icore/FileManager tools/song/test_pattern_history.cpp -o /tmp/tw_ph && /tmp/tw_ph
}
[[ -f tools/song/test_pattern_history.cpp ]] && run "packed Undo and Redo of patterns against whole copies (TG-088)" pattern_history_test
[[ -f tools/song/test_freeze.cpp ]] && run "Freeze and Unfreeze: identity, edits since, sounds, power cuts, project copies (TG-119)" song_test tools/song/test_freeze.cpp -DFREEZE_TEST
[[ -f tools/song/test_pattern_screen.cpp ]] && run "Pattern Tools screen: buttons at random, Undo, Revert and Keep, while it plays" song_test tools/song/test_pattern_screen.cpp -DPATTERN_SCREEN

seq_clock_test() {
  rm -f /tmp/tw_sc
  g++ -std=gnu++20 -O2 -Wall -Wextra $(brk seqclock) -Icore/source tools/perf/test_seq_clock.cpp -o /tmp/tw_sc && /tmp/tw_sc
}
[[ -f tools/perf/test_seq_clock.cpp ]] && run "sequencer internal clock (OD-010): micro-steps and MIDI clock offsets as before" seq_clock_test

[[ -f tools/perf/test_menu_counts.py ]] && run "Config menus have a place for every item, all three Trackers" python3 tools/perf/test_menu_counts.py
[[ -f tools/impulses/test_impulses.py ]] && run "impulse responses: format, levels, decay, no two alike; through both reverbs (TG-154)" bash -c "python3 tools/impulses/test_impulses.py --same && python3 tools/impulses/test_with_effects.py"
[[ -f tools/perf/test_ui_text.py ]] && run "CRAFTY and patch editor texts (TWP-070 to 074), SUB2's 128 presets" python3 tools/perf/test_ui_text.py
[[ -f tools/crafty_library/run_bank_tests.sh ]] && run "CRAFTY banks, wavetable browser, library screen, favourites; file waves as in v1.22.0 (TWP-074, 078, 079, TG-111, 153, 156)" tools/crafty_library/run_bank_tests.sh

dsp_test() { bash tools/perf/dsp/run_dsp_checks.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/dsp_equivalence.txt"; }
[[ -f tools/perf/dsp/run_dsp_checks.sh ]] && run "deterministic DSP comparisons" dsp_test
[[ -f tools/perf/test_card_folder.py ]] && run "SD card: a power cut while a file is written leaves its folder readable (TWP-083)" python3 tools/perf/test_card_folder.py
# The same engines built with the firmware's own compiler and options, run on an emulated Cortex-M7
# (tools/perf/arm): what the compiler fuses into multiply-adds, and the Tracker's maths library, are then
# the real ones. Bit-exact means every case's hash is equal. Needs qemu-system-arm (CI installs it).
arm_test() { bash tools/perf/arm/compare_arm.sh 0129fc188a3bb5d425eff8beb6840b94243776ab "$OUT/arm_equivalence.txt"; }
[[ -f tools/perf/arm/compare_arm.sh ]] && command -v qemu-system-arm >/dev/null && run "engines on the firmware's compiler (emulated Cortex-M7): baseline against candidate" arm_test
[[ -f tools/song/test_mixer_scenes.py ]] && run "ducking and mixer snapshots: every block, fades, recall while it plays, power cuts, damaged files (TG-126, 127, 133)" python3 tools/song/test_mixer_scenes.py
preset_offsets_test() {
  ( cd core && g++ -w -std=gnu++20 -O1 -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX -I./include -I./config -I./source -I./synth -I./synth/engines -I./libs -I../util/include -I../util/3rdparty -I../synth/include \
    synth/engines/{Sub,Sub2,Juno,Reese}SynthVoice.cpp synth/engines/PresetOffsets.cpp ../tools/song/test_preset_offsets.cpp -o /tmp/tw_po ) && /tmp/tw_po
}
[[ -f tools/song/test_preset_offsets.cpp ]] && run "knobs that count from a preset, and the picture of a filter (TG-109, 115, 116)" preset_offsets_test
[[ -f tools/song/test_performance_scenes.py ]] && run "performance scenes: as the same pads pressed on a Tracker at rest (TG-099)" python3 tools/song/test_performance_scenes.py
[[ -f tools/song/test_dry_render.py ]] && run "freeze: the parts without the master, from the first step to the end of the tail (TG-119, 135)" python3 tools/song/test_dry_render.py
[[ -f tools/song/test_master_eq.cpp ]] && run "the Master EQ in exports (TG-121)" bash -c "g++ -std=gnu++20 -O1 -Wall -fsanitize=address,undefined -Icore/Exporter tools/song/test_master_eq.cpp -o /tmp/tw_eq && /tmp/tw_eq"
[[ -f tools/song/test_groove_store.py ]] && run "your own grooves on the card: power cuts, full card, damaged file (TG-074)" python3 tools/song/test_groove_store.py
[[ -f tools/song/test_key_zones.py ]] && run "multisample instruments: names, zones, hand-over, their file with power cuts (TG-120)" python3 tools/song/test_key_zones.py
[[ -f tools/song/test_multisample.py ]] && run "multisample saved, loaded and doubled as a folder, with failing and damaged cards (TG-120)" python3 tools/song/test_multisample.py
[[ -f tools/song/test_auto_sample.cpp ]] && run "recorded takes: trimming, root, loops with crossfade (TG-120)" bash -c 'g++ -std=gnu++20 -O1 -g -w -fsanitize=address,undefined tools/song/test_auto_sample.cpp -o /tmp/tw_take && /tmp/tw_take'
[[ -f tools/song/test_auto_sampler.py ]] && run "recording a synthesiser: plan, notes, takes, stop (TG-120)" python3 tools/song/test_auto_sampler.py
[[ -f tools/song/test_save_result.py ]] && run "a project counts as saved only when all its parts were copied (TG-119)" python3 tools/song/test_save_result.py
[[ -f tools/song/test_pattern_store.py ]] && run "pattern snapshots and clips on the card: power cuts, full card, damaged file (TG-086, 087)" python3 tools/song/test_pattern_store.py
[[ -f tools/song/test_envelope_shape.cpp ]] && run "the picture of an envelope: every setting (TG-115)" bash -c "g++ -std=gnu++20 -O1 -Wall -fsanitize=address,undefined -Icore/synth tools/song/test_envelope_shape.cpp -o /tmp/tw_env && /tmp/tw_env"
mod_routes_test() {
  local d; d=$(mktemp -d)
  ( cd core && for c in synth/crafty/*.c synth/dreadnought/*.c; do gcc -w -O0 -Isynth/crafty -Isynth/dreadnought -c "$c" -o "$d/$(basename "$c").o" || exit 1; done
    g++ -w -std=gnu++20 -O0 -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX -no-pie -ffunction-sections -Wl,--gc-sections,--unresolved-symbols=ignore-all -I./include -I./config -I./source -I./synth -I./synth/engines -I./synth/crafty -I./libs -I../util/include -I../util/3rdparty -I../synth/include \
    synth/engines/*SynthVoice.cpp synth/engines/{PresetOffsets,CraftyTables}.cpp ../tools/perf/dsp/crafty_host_stub.cpp ../tools/song/test_mod_routes.cpp "$d"/*.o -o "$d/t" ) && "$d/t"; local rc=$?; rm -r "$d"; return $rc
}
[[ -f tools/song/test_mod_routes.cpp ]] && run "what moves what in a patch, every synth (TG-114)" mod_routes_test
[[ -f tools/song/test_preset_tools.py ]] && run "preset steps, A/B compare on a failing card, Mutate for every synth (TG-103, 107, 108)" python3 tools/song/test_preset_tools.py
[[ -f tools/fx/test_sample_places.py ]] && run "favourite sample folders and samples used last: power cuts, full card, a file made by hand (TG-001, 002)" python3 tools/fx/test_sample_places.py
[[ -f tools/fx/test_effects_arm.py ]] && command -v qemu-system-arm >/dev/null && run "built effect files (.ptfx) on an emulated Cortex-M7, from any address" python3 tools/fx/test_effects_arm.py
[[ -f tools/fx/test_subfolders.py ]] && run "effects, themes and fonts in subfolders (CE-029)" python3 tools/fx/test_subfolders.py
[[ -f tools/fx/test_dx_banks.py ]] && run "DX7 banks in subfolders (CE-029)" python3 tools/fx/test_dx_banks.py
[[ -f tools/archive/run_archive_tests.py ]] && run "projects: check, collect, restore on another card with the same sound; damage, full card, power cuts (TG-157 to 163, 178)" python3 tools/archive/run_archive_tests.py
[[ -f tools/perf/display/test_dma_cache.py ]] && run "display DMA against a write-back data cache: every list whole, nothing waits for ever; v1.23.0's driver fails (TWP-086)" bash -c "python3 tools/perf/display/test_dma_cache.py && python3 tools/perf/display/test_dma_cache.py 29d76f2c"
[[ -f tools/perf/test_safe_boot.py ]] && run "Safe Boot: asks after two crashes or with Shift; the last project is never changed or deleted (TG-179)" python3 tools/perf/test_safe_boot.py
[[ -f tools/perf/display/test_display.sh ]] && command -v qemu-system-arm >/dev/null && run "display lists: 400 random screen actions, failing transfers, little memory (CE-001)" bash tools/perf/display/test_display.sh

{
  echo
  echo "mandatory tests: $TOTAL run, $FAILED failed"
  [[ -n "$BREAK" ]] && echo "NOTE: TW_SELFTEST_BREAK=$BREAK was set: one failure is deliberate"
} >> "$SUMMARY"

echo "===== mandatory_tests.txt"; cat "$LOG"
[[ -f "$OUT/dsp_equivalence.txt" ]] && { echo "===== dsp_equivalence.txt"; cat "$OUT/dsp_equivalence.txt"; }
echo "===== mandatory_tests_summary.txt"; cat "$SUMMARY"
if [[ $FAILED -ne 0 ]]; then
  echo "::error::mandatory host tests failed ($FAILED of $TOTAL)"
  exit 1
fi
exit 0
