# Twisted release: the release that this one is compared with, and what must be equal: the source (check_source.sh) and the
# memory (MEMORY below). Sourced by make_release_package.sh, which sets WORK (a temporary folder), T (tools/release), TC
# (toolchain prefix) and the image names. verify_saved_build.sh, for the v1.21.0 build only, has its own copy.
ACCEPTED=5f3e8eb14fdd4766071e67092d3545a247b6d628
ACCEPTED_VER=1.23.1                                   # published 31 Dec 2026, tested by the owner: 6 of 6 and 12 of 12
ACCEPTED_RUN=53011807764                              # the run that built it
ACCEPTED_SHA=e2fd9595a161b9109f0c053df01ba0b982e23685b016dc6d46068c9674ebf4c7   # its firmware file, all 64 characters
STACK_ACCEPTED=7272                                   # documented exception for the CRAFTY library chain; the limit stays 6144
SOURCE=a8df924590a971f7ea6f19aa51ecdfbf05143243          # 1.26.0: 1.25.0 with freeze, ducking, mixer snapshots, scenes, 64 slices, morph, section export, Master EQ in exports (docs/tasks/release-1.26.0.md)
MEMORY="ITC=130408 DTC=354936..354960 OC=30376 EXT=67067244"   # of that source, as the linker counts it. DTC is a range: the C library in
# GitHub's compiler package takes 4 bytes more than the one used for the review (docs/tasks/release-1.22.0.md)
sha() { sha256sum "$1" | cut -d' ' -f1; }
one() { # folder path-ending: the one file whose path ends like that
  local f; mapfile -t f < <(find "$1" -type f -path "*/$2" | sort)
  [[ ${#f[@]} == 1 ]] || { echo "::error::${#f[@]} files named $2 in the download, not 1:" >&2; find "$1" -type f | head -40 >&2; return 1; }
  echo "${f[0]}"
}
get_accepted() { # the firmware and symbols from the published release; the linker map from its build run (kept until 30 March 2027)
  local axf map
  gh release download "v$ACCEPTED_VER" -R "$GITHUB_REPOSITORY" -p "TrackerPlus_Twisted_$ACCEPTED_VER.ptf" -p Twisted_Symbols.zip -D "$WORK/old" &&
  unzip -q "$WORK/old/Twisted_Symbols.zip" -d "$WORK/old/sym" &&
  gh run download "$ACCEPTED_RUN" -R "$GITHUB_REPOSITORY" -n engineering-reports -D "$WORK/rep" &&
  map=$(one "$WORK/rep" TrackerPlus.map) && cp "$map" "$WORK/accepted.map" &&
  axf=$(one "$WORK/old/sym" "TrackerPlus_${ACCEPTED_VER}_${ACCEPTED:0:7}.axf") &&
  cp "$axf" "$WORK/accepted.axf" && cp "$WORK/old/TrackerPlus_Twisted_$ACCEPTED_VER.ptf" "$WORK/accepted.ptf" &&
  echo "v$ACCEPTED_VER firmware: $(sha "$WORK/accepted.ptf")" && echo "required:         $ACCEPTED_SHA" &&
  [[ ${#ACCEPTED_SHA} == 64 && "$(sha "$WORK/accepted.ptf")" == "$ACCEPTED_SHA" ]]
}
stack_ok() { # image.axf
  local r n; r=$(python3 -I "$T/stack_compare.py" "$WORK/accepted.axf" "$1" "$TC"); echo "$r"
  n=$(sed -nE 's/^candidate: .*deepest chain ([0-9]+) B$/\1/p' <<< "$r")
  echo "limit 6144 B (unchanged); exception for the CRAFTY library chain: at most $STACK_ACCEPTED B; here: ${n:-none}"
  [[ -n "$n" && "$n" -le "$STACK_ACCEPTED" ]]
}
