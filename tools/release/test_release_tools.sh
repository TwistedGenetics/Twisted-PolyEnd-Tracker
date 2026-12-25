#!/usr/bin/env bash
# Twisted release: tests of the release tools themselves, without a firmware build or a network.
#   test_release_tools.sh <a real Tracker+ .ptf>
# Each check must pass on good files and refuse damaged ones.
set -uo pipefail
ROOT=$(git rev-parse --show-toplevel); cd "$ROOT"
PTF=$(realpath "${1:?a Tracker+ .ptf}"); W=$(mktemp -d); BAD=0
ok()  { if "${@:2}" > "$W/log" 2>&1; then echo "ok      $1"; else echo "WRONG   $1 (should pass)"; tail -3 "$W/log"; BAD=1; fi; }
no()  { if "${@:2}" > "$W/log" 2>&1; then echo "WRONG   $1 (should be refused)"; BAD=1; else echo "refused $1: $(tail -1 "$W/log" | cut -c1-110)"; fi; }
V=1.21.0; C=$(git rev-parse HEAD); FW=TrackerPlus_Twisted_$V.ptf
new() { # a good folder of release files
  rm -rf "$W/r"; mkdir "$W/r"; cp "$PTF" "$W/r/$FW"; S=$(sha256sum "$PTF" | cut -d' ' -f1)
  printf 'version: %s\ncommit: %s\nrun: 7\nfirmware_sha256: %s\n' "$V" "$C" "$S" > "$W/r/BUILD_INFO.txt"
  echo "ALL RELEASE CHECKS PASSED" > "$W/r/TEST_RESULTS.txt"; sums; }
sums() { ( cd "$W/r"; rm -f SHA256SUMS.txt; sha256sum * > "$W/s"; mv "$W/s" SHA256SUMS.txt ); }
verify() { bash tools/release/verify_release_files.sh "$W/r" "$V" "$C" "${RUNNO:-7}" "${WANT:-$S}"; }
new; ok "good release files" verify
new; printf x >> "$W/r/$FW"; no "firmware changed after the build" verify
new; printf x >> "$W/r/$FW"; sums; no "another firmware, sums rewritten" verify
new; WANT=$(printf '0%.0s' {1..64}) no "SHA-256 of another file given" verify
new; WANT=abc no "short SHA-256" verify
new; RUNNO=8 no "files of another run" verify
new; echo x > "$W/r/extra"; no "file that is not listed" verify
new; rm "$W/r/TEST_RESULTS.txt"; no "file missing" verify
new; echo "FAILED: x" > "$W/r/TEST_RESULTS.txt"; sums; no "a release check had failed" verify
cmpf() { python3 -I -c 'import sys; sys.path.insert(0,"tools/release"); import image_compare as i; i.compare_files(*sys.argv[1:3])' "$1" "$2"; }
ok "firmware file read, same file" cmpf "$PTF" "$PTF"; grep -q '; 0 bytes differ' "$W/log" || { echo "WRONG   same file differs"; BAD=1; }
sed '100s/.$/0/;100s/^\(.\{12\}\)./\1F/' "$PTF" > "$W/d.ptf"; no "damaged firmware line" cmpf "$PTF" "$W/d.ptf"
ok "source check on this commit" bash tools/release/check_source.sh --after-build
src() { # a commit on top with one change, then the check, in a throw-away worktree
  git worktree add -q --detach "$W/wt" HEAD; ( cd "$W/wt" && eval "$1" && git add -A && git -c user.name=t -c user.email=t@t commit -qm t && bash tools/release/check_source.sh ); local r=$?
  git worktree remove --force "$W/wt"; return $r; }
ok "document changed" src 'echo x >> README.md'
no "synth source changed" src 'echo "//" >> core/synth/Synth.cpp'
no "project format source changed" src 'echo "//" >> core/source/mtStructs.h'
no "linker script changed" src 'echo "/* */" >> platforms/imx/linker/linkerScript.ld'
no "preset bank changed" src 'printf x >> "tools/crafty_library/library/Banks/08 Leads.crbank"'
no "build option added to version.mk" src 'echo "CUSTOM := 1" >> version.mk'
[[ $BAD == 0 ]] && echo "RELEASE TOOLS OK"; exit $BAD
