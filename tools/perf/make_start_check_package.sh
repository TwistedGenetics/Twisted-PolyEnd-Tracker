#!/usr/bin/env bash
# Twisted Performance Recovery Programme - start-up check package (IR-013, review 06 item 6).
# One build per package: Build A (boot trace only) or Build B (profiler, no benchmark runner).
# Contains only: that firmware, the recovery firmware, the card's /Firmware folder,
# the verifier, printable instructions and a SHA-256 manifest. No benchmark files.
set -euo pipefail
RECOVERY_TAG=v1.20.1
RECOVERY_FILE=TrackerPlus_Twisted_1.20.1.ptf
RECOVERY_SHA=3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da
SHA=$(git rev-parse --short=7 HEAD)

if ls build/TrackerPlus_BOOT_*.ptf >/dev/null 2>&1; then
  STEP=A; FW=$(ls build/TrackerPlus_BOOT_*.ptf | head -1)
  WHAT="Build A is the v1.20.1 firmware with a start-up trace and a few failure counters added. It has no profiler and no benchmark runner."
  PREVIOUS=""
  ALSO=""
  D_EXTRA=""
  D_FILES=""
  MINUTES=10
  MEANING="If Build A starts, the build process and the start-up trace are sound on your Tracker, and Build B can be reviewed for flashing. If it does not start, the fault is not in the profiling code, and TwistedCrash.txt should say how far the start-up got."
elif ls build/TrackerPlus_DIAG_*.ptf >/dev/null 2>&1; then
  # This branch packages the fifth consolidated candidate only (Build H): the firmware source is exactly that
  # of the reviewed candidate 2bf269f (checked below); profiler on, benchmark runner off, no CRAFTY stage timing.
  STEP=H; FW=$(ls build/TrackerPlus_DIAG_*.ptf | head -1)
  SOURCE=2bf269f
  if grep -q "TWISTED_CR_STAGES" <<< "${CUSTOM_DEFINES:-}"; then
    echo "::error::Build H is for CPU comparisons: CRAFTY stage timing must be off"; exit 1
  fi
  if ! git diff --quiet "$SOURCE" HEAD -- core platforms synth util editor-fx-sdk Makefile version.mk; then
    echo "::error::the firmware source differs from the reviewed candidate $SOURCE"; git diff --stat "$SOURCE" HEAD -- core platforms synth util editor-fx-sdk Makefile version.mk; exit 1
  fi
  WHAT="Build H is Build G with four further changes. CRAFTY's reverb and oscillators do the same sums with less overhead. CRAFTY's reverb, once it has died away to exact silence, skips the work that cannot change it. The audio mixer can no longer lose a mix when its memory blocks run out. The profiler now records where the slowest audio block's time went. Every change was checked to give exactly the same sound, bit for bit, on the firmware's own compiler. As in Build G, there is no CRAFTY stage timing, so its CPU figures can be compared with Build G's. The profiler is on and writes <span class=\"file\">/TwistedPerf.txt</span>; the automated benchmark runner is not in it."
  PREVIOUS=" (Build G ran on your Tracker without faults)"
  ALSO=" and <span class=\"file\">/TwistedPerf.txt</span> (the profiler's report)"
  D_EXTRA="
  <li><span class=\"tick\"></span><b>CRAFTY, and listen.</b> For about <b>3 minutes</b>: change a synth instrument to CRAFTY and back to another synth type, open CRAFTY's patch editor and move through the sections, <b>3 times</b>. If the Tracker restarts or shows <b>Restarted after a freeze</b>, note what you had just done, then carry on.</li>
  <li><span class=\"tick\"></span><b>Listen to the endings.</b> Play a project with <b>CRAFTY and reverb</b>. Press <b>Stop</b> while a sound is ringing and listen until the reverb has died away: it should fade as on Build G, <b>not stop suddenly or click</b>. Press Play again: the first notes should sound as usual. Do this <b>twice</b>, the second time after waiting a full minute with nothing playing.</li>
  <li><span class=\"tick\"></span><b>Collect CPU figures</b>, with the <b>same projects in the same order as on Build G</b>, so that the two can be compared. The profiler writes one report each time playback stops:
    <ol type=\"a\">
      <li>Open your <b>busy</b> project. Press <b>Play</b>. Let it play for <b>2 minutes</b>. Press <b>Stop</b>. <b>Wait 30 seconds</b> without touching anything.</li>
      <li>Open your <b>light</b> project. Play for <b>1 minute</b>. Stop. Wait 30 seconds.</li>
      <li>If you ran a third project on Build G, run it again the same way. Note which project was which, in order.</li>
    </ol>
    <b>Listen</b> while they play: note anything that sounds different from Build G, or any click or gap.</li>"
  D_FILES=", and <span class=\"file\">/TwistedPerf.txt</span> (the CPU data). Send both files themselves, not a summary: the slowest block's figures are only in the raw file"
  MINUTES=25
  MEANING="Build H should sound exactly like Build G. The CPU figures are compared with Build G's, project by project; that is only fair where the same project was played the same way in both. No saving is claimed until those figures show one. In TwistedPerf.txt, allocation_failures should be 0 in every report, and the new audio_slowest_block_us line shows which part of the slowest block took the time. If Build H does not start, TwistedCrash.txt should say which stage it reached."
else
  echo "::error::no Build A (BOOT) or candidate (DIAG) firmware in build/: nothing to package"; exit 1
fi
if ls build/TrackerPlus_PERF_*.ptf >/dev/null 2>&1; then echo "::error::unexpected PERF firmware beside the start-check build"; exit 1; fi

PKG="build/StartCheckPackage_$STEP"
rm -rf "$PKG"
mkdir -p "$PKG/1_BUILD_${STEP}_FIRMWARE" "$PKG/2_RECOVERY_FIRMWARE" "$PKG/3_SD_CARD/Firmware" "$PKG/4_TOOLS" "$PKG/5_RECOVERY_CARD/Firmware"
cp "$FW" "$PKG/1_BUILD_${STEP}_FIRMWARE/"
FW_NAME=$(basename "$FW")
FW_SHA=$(sha256sum "$FW" | cut -d' ' -f1)

gh release download "$RECOVERY_TAG" -p "$RECOVERY_FILE" -D "$PKG/2_RECOVERY_FIRMWARE" --clobber
GOT=$(sha256sum "$PKG/2_RECOVERY_FIRMWARE/$RECOVERY_FILE" | cut -d' ' -f1)
if [[ "$GOT" != "$RECOVERY_SHA" ]]; then
  echo "::error::recovery firmware hash $GOT does not match the recorded $RECOVERY_SHA"; exit 1
fi
cp "$FW" "$PKG/2_RECOVERY_FIRMWARE/$RECOVERY_FILE" "$PKG/3_SD_CARD/Firmware/"
# Review 07: during reset-button recovery /Firmware must hold only the recovery firmware
cp "$PKG/2_RECOVERY_FIRMWARE/$RECOVERY_FILE" "$PKG/5_RECOVERY_CARD/Firmware/"
cp tools/perf/package/verify_package.py "$PKG/4_TOOLS/"
# An approved build is packaged only if it is byte for byte the approved file
if [[ -n "${TW_EXPECT_FW_SHA:-}" && "$FW_SHA" != "$TW_EXPECT_FW_SHA" ]]; then
  echo "::error::firmware hash $FW_SHA is not the approved $TW_EXPECT_FW_SHA"; exit 1
fi
[[ -n "${TW_EXPECT_FW_SHA:-}" ]] && echo "firmware is the approved file: $FW_SHA"

python3 - "$PKG/INSTRUCTIONS.html" <<PY
import sys
t = open("tools/perf/package/START_CHECK.html", encoding="utf-8").read()
for k, v in {
    "__STEP__": """$STEP""", "__COMMIT__": """$SHA""", "__WHAT__": """$WHAT""", "__PREVIOUS__": """$PREVIOUS""",
    "__ALSO__": """$ALSO""", "__D_EXTRA__": """$D_EXTRA""", "__MINUTES__": """$MINUTES""", "__D_FILES__": """$D_FILES""", "__MEANING__": """$MEANING""",
    "__FW_FILE__": """$FW_NAME""", "__FW_SHA__": """$FW_SHA""",
    "__RECOVERY_FILE__": """$RECOVERY_FILE""", "__RECOVERY_SHA__": """$RECOVERY_SHA""",
}.items():
    t = t.replace(k, v)
assert "__" not in t.replace("__init__", ""), "unfilled placeholder"
open(sys.argv[1], "w", encoding="utf-8").write(t)
PY

# Only what is necessary: fail if anything else got in
EXPECT=$(printf '%s\n' "./1_BUILD_${STEP}_FIRMWARE/$FW_NAME" "./2_RECOVERY_FIRMWARE/$RECOVERY_FILE" "./3_SD_CARD/Firmware/$FW_NAME" "./3_SD_CARD/Firmware/$RECOVERY_FILE" "./4_TOOLS/verify_package.py" "./5_RECOVERY_CARD/Firmware/$RECOVERY_FILE" "./INSTRUCTIONS.html" | sort)
HAVE=$(cd "$PKG" && find . -type f | sort)
if [[ "$EXPECT" != "$HAVE" ]]; then echo "::error::unexpected package contents"; echo "$HAVE"; exit 1; fi

( cd "$PKG" && find . -type f ! -name MANIFEST.sha256 -print0 | sort -z | xargs -0 sha256sum > MANIFEST.sha256 )
python3 "$PKG/4_TOOLS/verify_package.py" "$PKG" --card "$PKG/3_SD_CARD"
python3 "$PKG/4_TOOLS/verify_package.py" "$PKG" --recovery-card "$PKG/5_RECOVERY_CARD"
# the check must refuse a card that still has another firmware file on it
if python3 "$PKG/4_TOOLS/verify_package.py" "$PKG" --recovery-card "$PKG/3_SD_CARD" > /tmp/rc_neg.txt 2>&1; then
  echo "::error::recovery-card check accepted a card with two firmware files"; exit 1
fi
echo "recovery-card check refuses the two-file card: $(tail -1 /tmp/rc_neg.txt)"
echo "== start-up check package, Build $STEP, $SHA"
cat "$PKG/MANIFEST.sha256"
echo "STEP=$STEP" >> "${GITHUB_ENV:-/dev/null}"
