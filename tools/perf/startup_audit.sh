#!/usr/bin/env bash
# IR-013: start-up audit of every i.MX image that was built. See startup_audit.py.
# Usage: startup_audit.sh [--strict]    (run from the repository root after `make all`)
set -u
TOOLCHAIN="${TOOLCHAIN:-}"
if [[ -z "$TOOLCHAIN" ]]; then
  if [[ -x agt/10.3/bin/arm-none-eabi-gcc ]]; then TOOLCHAIN="$PWD/agt/10.3/bin/arm-none-eabi-"; else TOOLCHAIN="arm-none-eabi-"; fi
fi
OUT=build/reports
mkdir -p "$OUT"
status=0
found=0
for axf in platforms/imx/build-*/*.axf; do
  [[ -f "$axf" ]] || continue
  found=1
  name=$(basename "$axf" .axf)
  echo "===== ${name}_startup_audit.txt"
  python3 tools/perf/startup_audit.py "$TOOLCHAIN" "$axf" "$@" | tee "$OUT/${name}_startup_audit.txt"
  rc=${PIPESTATUS[0]}
  echo "startup audit exit status: $rc"
  [[ $rc -ne 0 ]] && status=1
done
[[ $found -eq 0 ]] && { echo "startup audit: no i.MX image found"; status=1; }
exit $status
