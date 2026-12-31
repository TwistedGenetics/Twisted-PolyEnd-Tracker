#!/usr/bin/env bash
# Twisted release: tests of the release tools themselves, without a firmware build or a network.
#   test_release_tools.sh <a real Tracker+ .ptf>
# Each check must pass on good files and refuse damaged ones.
set -uo pipefail
ROOT=$(git rev-parse --show-toplevel); cd "$ROOT"
PTF=$(realpath "${1:?a Tracker+ .ptf}"); W=$(mktemp -d); BAD=0
ok()  { if "${@:2}" > "$W/log" 2>&1; then echo "ok      $1"; else echo "WRONG   $1 (should pass)"; tail -3 "$W/log"; BAD=1; fi; }
no()  { if "${@:2}" > "$W/log" 2>&1; then echo "WRONG   $1 (should be refused)"; BAD=1; else echo "refused $1: $(tail -1 "$W/log" | cut -c1-110)"; fi; }
V=1.22.0; C=$(git rev-parse HEAD); FW=TrackerPlus_Twisted_$V.ptf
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
no "the corrected test program changed again" src 'echo "//" >> tools/fx/test_card_files.cpp'
no "another test program changed" src 'echo "//" >> tools/fx/test_break_lab.cpp'
no "synth source changed" src 'echo "//" >> core/synth/Synth.cpp'
no "project format source changed" src 'echo "//" >> core/source/mtStructs.h'
no "linker script changed" src 'echo "/* */" >> platforms/imx/linker/linkerScript.ld'
no "preset bank changed" src 'printf x >> "tools/crafty_library/library/Banks/08 Leads.crbank"'
no "build option added to version.mk" src 'echo "CUSTOM := 1" >> version.mk'
# Publishing, against a stand-in for GitHub's gh: PUB says whether the release went public
mkdir -p "$W/bin"; cat > "$W/bin/gh" <<'GH'
#!/usr/bin/env bash
S="$FAKE"; echo "$*" >> "$S/calls"
case "$1 $2" in
  "release create") cat "${@: -1}" > "$S/notes"; shift 3; mkdir -p "$S/up"; while [[ "$1" != --* ]]; do cp "$1" "$S/up/"; shift; done; echo true > "$S/draft"
                    [[ "$CASE" != upload ]] || printf x >> "$S/up/BUILD_INFO.txt";;
  "release download") cp "$S"/up/* "$5/";;
  "release view") [[ "$CASE" == target ]] && echo "$3 main true" || echo "$3 $GOOD $(cat "$S/draft")";;
  "release edit") [[ "$*" == *draft=false* ]] && { echo false > "$S/draft"; [[ "$CASE" != moved ]] || touch "$S/bad"; } || echo true > "$S/draft";;
  "api -X") [[ "$CASE" != exists ]] || { echo "Reference already exists" >&2; exit 1; };;
  "api repos/"*) T=commit; C=$GOOD; [[ "$CASE" != wrongtag && ! -e "$S/bad" ]] || C=$(printf '1%.0s' {1..40}); [[ "$CASE" != annotated ]] || T=tag
                 [[ "$CASE" != notag ]] || exit 1; echo "refs/tags/v1.22.0 $T $C";;
esac
GH
chmod +x "$W/bin/gh"
pub() { new; rm -rf "$W/f"; mkdir "$W/f"; echo true > "$W/f/draft"; cp docs/release/RELEASE_NOTES.md "$W/r/"; sums
  PATH="$W/bin:$PATH" FAKE="$W/f" CASE="$1" GOOD="$C" GH_REPO=x/y bash tools/release/publish_release.sh "$W/r" "$V" "${2:-$C}" 7 "$S"; }
isdraft() { [[ "$(cat "$W/f/draft")" == true ]] || { echo "WRONG   $1: it went public"; BAD=1; }; }
ok "publish: tag on the approved commit" pub good; [[ "$(cat "$W/f/draft")" == false ]] || { echo "WRONG   not published"; BAD=1; }
for k in "upload:uploaded file differs" "exists:tag exists already" "notag:tag cannot be read" "wrongtag:tag on another commit" "annotated:tag is not directly on a commit" "target:draft is for another target" "moved:tag moved while publishing"; do
  no "publish: ${k#*:}" pub "${k%%:*}"; isdraft "${k#*:}"
  [[ ${k%%:*} == moved ]] || ! grep -q 'draft=false' "$W/f/calls" || { echo "WRONG   ${k#*:}: publishing was attempted"; BAD=1; }
done
no "publish: another commit approved" pub good "$(printf '2%.0s' {1..40})"; isdraft "another commit"
no "publish: short commit" pub good "${C:0:7}"; isdraft "short commit"
# The one exception: the tools as they are refuse everything here; a copy with this test's own hashes shows what it needs
half() { new; echo "FAILED: four checks" > "$W/r/TEST_RESULTS.txt"; cp docs/release/RELEASE_NOTES.md "$W/r/"; sums; mkdir -p "$W/e"; EVF="$W/e/VERIFICATION_RESULTS.txt"
  printf 'evidence\n%s\n' "${1:-ALL OUTSTANDING CHECKS PASSED for $S}" > "$EVF"
  rm -rf "$W/t"; cp -r tools/release "$W/t"; h() { sha256sum "$1" | cut -d' ' -f1; }
  sed -i -e "s/^FW_SHA=.*/FW_SHA=$S/" -e "s/^RESULTS_SHA=.*/RESULTS_SHA=$(h "$W/r/TEST_RESULTS.txt")/" -e "s/^EVIDENCE_SHA=.*/EVIDENCE_SHA=$(h "$EVF")/" \
      -e "s/1.21.0 ca2a076[0-9a-f]* 51785418784 /$V $C 7 /" "$W/t/exception_1.21.0.sh"; }
ex() { bash "$W/t/verify_release_files.sh" "$W/r" "$V" "$C" "${RUNNO:-7}" "$S" "${1-$EVF}"; }
half; ok "exception: the named build with its evidence" ex
half; no "exception: without the evidence" ex ""
half; echo x >> "$EVF"; no "exception: another evidence file" ex
half "FAILED: OUTSTANDING 4"; no "exception: evidence with a failed check" ex
half; echo x >> "$W/r/TEST_RESULTS.txt"; sums; no "exception: other test results" ex
half; sed -i 's/run: 7/run: 8/' "$W/r/BUILD_INFO.txt"; sums; RUNNO=8 no "exception: another run" ex
half; no "exception: real hashes, another build" bash tools/release/verify_release_files.sh "$W/r" "$V" "$C" 7 "$S" "$EVF"
half; rm -rf "$W/f"; mkdir "$W/f"
expub() { PATH="$W/bin:$PATH" FAKE="$W/f" CASE=good GOOD="$C" GH_REPO=x/y bash "$W/t/publish_release.sh" "$W/r" "$V" "$C" 7 "$S" "$EVF"; }
ok "exception: published with the evidence beside the original files" expub
[[ "$(cat "$W/f/draft")" == false && -f "$W/f/up/VERIFICATION_RESULTS.txt" ]] && grep -q 'VERIFICATION_RESULTS' "$W/f/notes" || { echo "WRONG   evidence not published"; BAD=1; }
[[ $BAD == 0 ]] && echo "RELEASE TOOLS OK"; exit $BAD
