#!/usr/bin/env python3
"""Twisted Performance Recovery Programme - /TwistedPerf.txt analysis.

    python3 analyze_perf.py TwistedPerf.txt [TwistedPerf.old.txt ...] [--out summary]

Checks every record (header, footer, byte count and CRC-32) and only uses complete,
valid ones; broken or partial records are listed and skipped (review 02, IR-009).
Groups runs by benchmark label (B03, E05, ...) and writes <out>.md and <out>.csv with
the median of the runs for each benchmark, plus every warning that makes a set invalid
(lost or dropped reports, histogram total != block count, overruns, underruns).
Standard library only.
"""
import csv
import re
import statistics
import sys
import zlib

HEADER = re.compile(rb"=== Twisted perf record ([0-9A-F]{8})-(\d+): window (\d+), (.*?) -> (.*?), label \"(.*?)\" ===\r?\n")
FOOTER = re.compile(rb"=== end ([0-9A-F]{8})-(\d+) bytes=(\d+) crc32=([0-9A-F]{8}) ===")


def parse_records(data):
    good, bad = [], []
    starts = [m.start() for m in HEADER.finditer(data)]
    for i, start in enumerate(starts):
        limit = starts[i + 1] if i + 1 < len(starts) else len(data)
        h = HEADER.match(data, start)
        f = FOOTER.search(data, start, limit)
        rid = f"{h.group(1).decode()}-{h.group(2).decode()}"
        if f is None:
            bad.append((rid, "no footer (partial or interrupted write)"))
            continue
        body = data[start:f.start()]
        if f.group(1) != h.group(1) or f.group(2) != h.group(2):
            bad.append((rid, "footer belongs to another record"))
            continue
        if int(f.group(3)) != len(body):
            bad.append((rid, f"byte count {int(f.group(3))} != {len(body)}"))
            continue
        if (zlib.crc32(body) & 0xFFFFFFFF) != int(f.group(4), 16):
            bad.append((rid, "CRC mismatch"))
            continue
        good.append(parse_body(rid, h, body.decode("ascii", "replace")))
    # The same record id twice (should not happen): keep the first
    seen, unique = set(), []
    for r in good:
        if r["id"] in seen:
            bad.append((r["id"], "duplicate record id"))
            continue
        seen.add(r["id"])
        unique.append(r)
    return unique, bad


def num(text):
    m = re.match(r"\s*(-?[0-9.]+)", text)
    return float(m.group(1)) if m else None


def parse_body(rid, h, text):
    r = {"id": rid, "opened_by": h.group(4).decode(), "closed_by": h.group(5).decode(),
         "label": h.group(6).decode(), "engines": {}, "main": {}, "raw": text}
    section = None
    for line in text.splitlines():
        if line.startswith("engines:"):
            section = "engines"
            continue
        if line.startswith("main_loop:"):
            section = "main"
            continue
        if line.startswith("  ") and section:
            parts = line.split()
            if section == "engines" and len(parts) == 5:
                r["engines"][parts[0]] = {"renders": int(parts[1]), "mean_us": float(parts[2]),
                                          "max_us": float(parts[3]), "mean_pct": float(parts[4])}
            elif section == "main" and len(parts) == 4:
                r["main"][parts[0]] = {"max_us": float(parts[1]), "mean_us": float(parts[2])}
            continue
        section = None
        if ":" in line:
            k, v = line.split(":", 1)
            r[k.strip()] = v.strip()
    blocks = re.match(r"(\d+) \(histogram total (\d+)\)", r.get("audio_blocks", ""))
    r["blocks"] = int(blocks.group(1)) if blocks else 0
    r["hist_ok"] = bool(blocks) and blocks.group(1) == blocks.group(2)
    tel = r.get("report_telemetry", "")
    r["telemetry"] = {k: int(v) for k, v in re.findall(r"(\w+) (\d+)", tel)}
    return r


def pct(r, key):
    v = r.get(key, "")
    if v.startswith(">200"):
        return float("inf")
    return num(v)


def bench_id(label):
    m = re.match(r"([BEL]\d\d) run", label)
    return m.group(1) if m else None


def med(values):
    values = [v for v in values if v is not None]
    return statistics.median(values) if values else None


def fmt(v):
    if v is None:
        return "-"
    if v == float("inf"):
        return ">200"
    return f"{v:.1f}"


def main(argv):
    out = "perf_summary"
    files = []
    i = 0
    while i < len(argv):
        if argv[i] == "--out":
            out = argv[i + 1]
            i += 2
        else:
            files.append(argv[i])
            i += 1
    if not files:
        print(__doc__)
        return 2
    records, broken = [], []
    for name in files:
        with open(name, "rb") as fh:
            g, b = parse_records(fh.read())
        records += g
        broken += [(name, rid, why) for rid, why in b]

    groups = {}
    for r in records:
        b = bench_id(r["label"])
        if b:
            groups.setdefault(b, []).append(r)

    warnings = []
    for name, rid, why in broken:
        warnings.append(f"rejected record {rid} in {name}: {why}")
    # Telemetry counts since boot: any increase between records of one boot is a loss
    boots = {}
    for r in records:
        boots.setdefault(r["id"].split("-")[0], []).append(r)
    for boot, recs in boots.items():
        first, last = recs[0]["telemetry"], recs[-1]["telemetry"]
        for k in ("dropped", "lost"):
            if last.get(k, 0) > first.get(k, 0) or (len(recs) == 1 and last.get(k, 0)):
                warnings.append(f"boot {boot}: {k} reports went from {first.get(k, 0)} to {last.get(k, 0)} "
                                "(a run is missing; repeat the set)")
        if last.get("forced_handoffs", 0) > first.get("forced_handoffs", 0):
            warnings.append(f"boot {boot}: forced handoffs {last['forced_handoffs'] - first.get('forced_handoffs', 0)} "
                            "(the audio interrupt stopped for over 1 s during the session)")

    rows = []
    for b in sorted(groups):
        runs = groups[b]
        row = {
            "benchmark": b, "runs": len(runs),
            "mean_pct": med([pct(r, "audio_cpu_mean_pct") for r in runs]),
            "p99_pct": med([pct(r, "audio_cpu_p99_pct") for r in runs]),
            "p99_9_pct": med([pct(r, "audio_cpu_p99_9_pct") for r in runs]),
            "max_pct": med([pct(r, "audio_cpu_max_pct") for r in runs]),
            "max_us": med([num(r.get("audio_cpu_max_pct", "").split("max_time_us")[-1]) for r in runs]),
            "overruns": sum(int(num(r.get("deadline_overruns", "0")) or 0) for r in runs),
            "over_80": sum(int(num(r.get("over_80_pct_ceiling", "0")) or 0) for r in runs),
            "late": sum(int(num(r.get("late_callbacks", "0")) or 0) for r in runs),
            "alloc_fail": sum(int(num(r.get("allocation_failures", "0")) or 0) for r in runs),
            "underrun_samples": sum(int(num(r.get("streaming_underrun_samples", "0")) or 0) for r in runs),
            "heap_min": min((num(r.get("heap_free_min_bytes", "")) or 0) for r in runs),
            "stack_hw": max((num(r.get("stack_high_water_bytes_since_boot", "")) or 0) for r in runs),
            "audio_ms": med([num(r.get("audio_window_ms", "")) for r in runs]),
        }
        spread = [pct(r, "audio_cpu_mean_pct") for r in runs]
        spread = [s for s in spread if s is not None]
        row["mean_spread"] = (max(spread) - min(spread)) if len(spread) > 1 else 0.0
        for r in runs:
            if not r["hist_ok"]:
                warnings.append(f"{b} {r['id']}: histogram total does not match block count")
        if row["overruns"] or row["alloc_fail"] or row["underrun_samples"]:
            warnings.append(f"{b}: overruns {row['overruns']}, allocation failures {row['alloc_fail']}, "
                            f"underrun samples {row['underrun_samples']}")
        rows.append(row)

    engines = {}
    for r in records:
        for name, e in r["engines"].items():
            engines.setdefault(name, []).append(e)

    with open(out + ".csv", "w", newline="") as fh:
        if rows:
            w = csv.DictWriter(fh, fieldnames=list(rows[0].keys()))
            w.writeheader()
            w.writerows(rows)

    cost = next((r.get("profiler_cost_cycles min/mean") for r in records if "profiler_cost_cycles min/mean" in r), None)
    fw = records[0].get("firmware", "?") if records else "?"
    hw = records[0].get("hardware", "?") if records else "?"
    with open(out + ".md", "w") as fh:
        fh.write(f"# Perf summary\n\nFirmware: {fw}\n\nHardware: {hw}\n\n")
        fh.write(f"Valid records: {len(records)}; rejected: {len(broken)}\n\n")
        if cost:
            fh.write(f"Profiler cost (cycles, min/mean): {cost}\n\n")
        fh.write("| Bench | Runs | Mean % | p99 % | p99.9 % | Max % | Max µs | Spread (mean) | Overruns | >80 % | Late | Alloc fail | Underrun samples | Heap min | Stack HW | Audio ms |\n")
        fh.write("|" + "---|" * 16 + "\n")
        for r in rows:
            fh.write(f"| {r['benchmark']} | {r['runs']} | {fmt(r['mean_pct'])} | {fmt(r['p99_pct'])} | "
                     f"{fmt(r['p99_9_pct'])} | {fmt(r['max_pct'])} | {fmt(r['max_us'])} | {fmt(r['mean_spread'])} | "
                     f"{r['overruns']} | {r['over_80']} | {r['late']} | {r['alloc_fail']} | {r['underrun_samples']} | "
                     f"{int(r['heap_min'])} | {int(r['stack_hw'])} | {fmt(r['audio_ms'])} |\n")
        if engines:
            fh.write("\n## Engines (median over the runs that used them)\n\n| Engine | Records | Mean µs | Max µs | Mean % of period |\n|---|---|---|---|---|\n")
            for name in sorted(engines):
                es = engines[name]
                fh.write(f"| {name} | {len(es)} | {fmt(med([e['mean_us'] for e in es]))} | "
                         f"{fmt(max(e['max_us'] for e in es))} | {med([e['mean_pct'] for e in es]):.2f} |\n")
        fh.write("\n## Warnings\n\n")
        fh.write("".join(f"- {w}\n" for w in warnings) if warnings else "None.\n")
    print(f"{len(records)} valid records, {len(broken)} rejected, {len(rows)} benchmarks -> {out}.md / {out}.csv")
    for w in warnings:
        print("WARNING:", w)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
