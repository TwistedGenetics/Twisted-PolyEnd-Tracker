# Twisted release: the build that a release is compared with. For 1.22.0 this is still the image behind v1.21.0: it shows
# what changed. What must be equal is the source (check_source.sh) and the memory (MEMORY below).
# Sourced by make_release_package.sh and
# verify_saved_build.sh, which set WORK (a temporary folder), T (tools/release), TC (toolchain prefix) and the image names.
ACCEPTED=fc60c05e7713549b2921ec8c54d7267468e22396
ACCEPTED_RUN=51398627006                              # the CI run that built the accepted images
ACCEPTED_SHA=aa91005ea9e2d64cac7b7d10d2c47ff7c639d06b58ff078f96c06b0b139263ee   # the accepted production file, all 64 characters
STACK_ACCEPTED=7272                                   # documented exception for the CRAFTY library chain; the limit stays 6144
SOURCE=b8b385e7587394b1e070df6cfd9904b2d16a0c24          # 1.22.0: Milestone 2 with the card fix TWP-083
MEMORY="ITC=128400 DTC=356528 OC=27268 EXT=67092108"   # of that source as GitHub builds it (runs 52766923991 and 52790830383); the C library of the
# compiler package used elsewhere is 4 bytes smaller in DTC, so a local build says 356524 here
sha() { sha256sum "$1" | cut -d' ' -f1; }
one() { # folder path-ending: the one file whose path ends like that, whatever folders the artifact puts above it
  local f; mapfile -t f < <(find "$1" -type f -path "*/$2" | sort)
  [[ ${#f[@]} == 1 ]] || { echo "::error::${#f[@]} files named $2 in the download, not 1:" >&2; find "$1" -type f | head -40 >&2; return 1; }
  echo "${f[0]}"
}
get_accepted() {
  local axf ptf map
  gh run download "$ACCEPTED_RUN" -R "$GITHUB_REPOSITORY" -n "owner-package-$ACCEPTED" -D "$WORK/pkg" &&
  gh run download "$ACCEPTED_RUN" -R "$GITHUB_REPOSITORY" -n engineering-reports -D "$WORK/rep" &&
  axf=$(one "$WORK/pkg" "6_SYMBOLS/TrackerPlus_CE_${ACCEPTED:0:7}.axf") &&
  ptf=$(one "$WORK/pkg" "1_PRODUCTION_FIRMWARE/TrackerPlus_CE_${ACCEPTED:0:7}.ptf") &&
  map=$(one "$WORK/rep" TrackerPlus.map) &&
  cp "$axf" "$WORK/accepted.axf" && cp "$ptf" "$WORK/accepted.ptf" && cp "$map" "$WORK/accepted.map" &&
  echo "accepted firmware: $(sha "$WORK/accepted.ptf")" && echo "required:          $ACCEPTED_SHA" &&
  [[ ${#ACCEPTED_SHA} == 64 && "$(sha "$WORK/accepted.ptf")" == "$ACCEPTED_SHA" ]]
}
stack_ok() { # image.axf
  local r n; r=$(python3 -I "$T/stack_compare.py" "$WORK/accepted.axf" "$1" "$TC"); echo "$r"
  n=$(sed -nE 's/^candidate: .*deepest chain ([0-9]+) B$/\1/p' <<< "$r")
  echo "limit 6144 B (unchanged); exception for the source of ${ACCEPTED:0:7}: at most $STACK_ACCEPTED B; here: ${n:-none}"
  [[ -n "$n" && "$n" -le "$STACK_ACCEPTED" ]]
}
