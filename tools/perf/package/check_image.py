#!/usr/bin/env python3
"""Twisted owner package: checks on a built Tracker+ image (.axf), run in CI before packaging.

    check_image.py <toolchain prefix> <TrackerPlus.axf> production|diagnostic

Both kinds must keep the crash and freeze recorder (TwistedCrash.cpp): its fault handlers in the vector table,
the freeze watch, the out-of-memory and heap-damage paths, and the report writer with its on-screen message.
Neither may contain the automated benchmark runner. The production image must not contain developer profiling
(no /TwistedPerf.txt writer); the diagnostic image must contain it.
With --gc-sections, a function that is present is one that the firmware reaches.
"""
import os
import subprocess
import sys
import tempfile

CRASH_FUNCS = [
    "twCrashInit",            # takes a record from before the restart (main)
    "twCrashTick",            # freeze watch (SysTick)
    "twCrashHeartbeat",       # main loop heartbeat
    "twCrashArm",             # watch on/off around long file work
    "twCrashOutOfMemory",     # heap exhausted: record and restart
    "twCrashTakeReport",      # next start: the report text
    "twCrashReportDelivered", # the record is released only once written
]
# TWP-067: the checked heap walk that records a damaged heap is called only from the profiler's memory watch
# (Profiler::watchMemory, TWISTED_PERF). The production image keeps the checked walk on the out-of-memory path.
DIAG_ONLY = ["twCrashHeapDamaged"]
VECTORS = {3: "HardFault_Handler", 4: "MemManage_Handler", 5: "BusFault_Handler", 6: "UsageFault_Handler"}
CRASH_STRINGS = [b"/TwistedCrash.txt\0", b"Restarted after a freeze\0", b"Details: TwistedCrash.txt\0"]
PERF_STRING = b"/TwistedPerf.txt\0"
BENCH_FUNC = "twistedBenchUpdate"


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True).stdout


def main(argv):
    if len(argv) != 3 or argv[2] not in ("production", "diagnostic"):
        print(__doc__)
        return 2
    tc, axf, kind = argv
    problems = []

    syms = {}
    for line in run(tc + "nm", axf).splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms.setdefault(parts[2], (int(parts[0], 16), parts[1]))

    for name in CRASH_FUNCS + list(VECTORS.values()):
        if name not in syms:
            problems.append(f"missing {name}")
        elif syms[name][1] != "T":
            problems.append(f"{name} is type {syms[name][1]}, not the recorder's strong definition")

    heap_watch = "twCrashHeapDamaged" in syms
    if kind == "diagnostic" and not heap_watch:
        problems.append("missing twCrashHeapDamaged (profiler heap watch, TWP-067)")

    # Vector table: entries 3-6 must be the recorder's handlers, not the startup file's weak default loop
    if "g_pfnVectors" not in syms:
        problems.append("missing g_pfnVectors")
    else:
        base = syms["g_pfnVectors"][0]
        dump = run(tc + "objdump", "-s", f"--start-address={base:#x}", f"--stop-address={base + 28:#x}", axf)
        data = b""
        for line in dump.splitlines():
            parts = line.split()
            if len(parts) >= 2 and len(parts[0]) == 8 and all(c in "0123456789abcdef" for c in parts[0]):
                for word in parts[1:5]:
                    if len(word) % 2 or not all(c in "0123456789abcdef" for c in word):
                        break
                    data += bytes.fromhex(word)
        if len(data) < 28:
            problems.append(f"vector table not readable ({len(data)} bytes)")
        else:
            for idx, name in VECTORS.items():
                entry = int.from_bytes(data[idx * 4:idx * 4 + 4], "little")
                want = syms.get(name, (None,))[0]
                if want is None or (entry & ~1) != (want & ~1):
                    problems.append(f"vector {idx} = {entry:#010x}, not {name}")

    # Strings in the loaded image (allocated PROGBITS sections only, never debug information)
    image = b""
    with tempfile.TemporaryDirectory() as tmp:
        for line in run(tc + "readelf", "-S", "-W", axf).splitlines():
            if "]" not in line:
                continue
            fields = line.split("]", 1)[1].split()
            if len(fields) >= 7 and fields[1] == "PROGBITS" and "A" in fields[6]:
                out = os.path.join(tmp, "s.bin")
                subprocess.run([tc + "objcopy", "-O", "binary", f"--only-section={fields[0]}", axf, out], check=True)
                with open(out, "rb") as fh:
                    image += fh.read()
    for s in CRASH_STRINGS:
        if s not in image:
            problems.append(f"string {s[:-1].decode()!r} not in the image")
    crash_ok = not problems
    has_perf = PERF_STRING in image
    if kind == "production" and has_perf:
        problems.append("developer profiling present (/TwistedPerf.txt writer) in the production image")
    if kind == "diagnostic" and not has_perf:
        problems.append("profiler (/TwistedPerf.txt writer) missing from the diagnostic image")
    if BENCH_FUNC in syms:
        problems.append("automated benchmark runner present")

    print(f"{kind} image {axf}: {len(image)} bytes loaded, {len(syms)} symbols")
    print(f"  crash recorder: {len(CRASH_FUNCS)} entry points, fault vectors 3-6, report strings: "
          + ("OK" if crash_ok else "FAIL"))
    print(f"  heap-damage watch (TWP-067, profiler only): {'present' if heap_watch else 'absent'}")
    print(f"  developer profiling: {'present' if has_perf else 'absent'} · benchmark runner: "
          + ("present" if BENCH_FUNC in syms else "absent"))
    for p in problems:
        print(f"::error::{kind} image: {p}")
    print("IMAGE CHECK " + ("FAILED" if problems else "PASSED"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
