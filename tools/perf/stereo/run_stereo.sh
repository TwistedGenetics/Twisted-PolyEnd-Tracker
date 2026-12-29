#!/usr/bin/env bash
# D6 (approved 29 Dec 2026): songs play sample for sample as before the stereo start correction, and a pad or MIDI start
# no longer has its right side late. run_stereo.sh [earlier version, default the last one without the correction]
set -eu
ROOT=$(cd "$(dirname "$0")/../../.." && pwd); BASE=${1:-1693bc88}; d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
mkdir "$d/old"; git -C "$ROOT" archive "$BASE" core util synth platforms/imx/source | tar -x -C "$d/old"
bash "$ROOT/tools/perf/stereo/build.sh" "$d/old" "$d/a" & bash "$ROOT/tools/perf/stereo/build.sh" "$ROOT" "$d/b"; wait $!
python3 "$ROOT/tools/perf/stereo/compare_stereo.py" "$d/a" "$d/b"
