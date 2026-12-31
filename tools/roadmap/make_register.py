#!/usr/bin/env python3
"""Writes docs/DEVELOPMENT_REGISTER.md from the owner's roadmap (never edited here) and tools/roadmap/status.tsv.

status.tsv: ID, status, workstream, depends on, evidence or outstanding issue, acceptance. Only IDs that differ from
their group's default need a line. Every ID of the roadmap appears once; an unknown ID or status stops the script.
"""
import re
import sys

STATUS = ["Done", "Hardware-verified", "Built, not tried on a Tracker", "Implemented", "Partly done", "In progress", "Approved, not started", "Needs a decision", "Proposed", "Deferred", "Rejected"]
# first ID, last ID, status, workstream, depends on, acceptance
GROUPS = [
    ("CE", 1, 8, "Approved, not started", "A", "D1", "Same sound, or an approved change; lower CPU measured on the unit; no loss of sample memory"),
    ("CE", 9, 22, "Needs a decision", "B", "D1", "Old projects open with the right synth and sound; sample memory kept"),
    ("CE", 23, 35, "Approved, not started", "B", "D1 (card layout)", "No file lost on the owner's card; old paths still read"),
    ("CE", 36, 46, "Approved, not started", "D", "", "Effect runs on the unit; output matches Polyend's own build of it"),
    ("CE", 47, 56, "Approved, not started", "E", "", "Old projects unchanged; tests pass"),
    ("TG", 1, 10, "Proposed", "B", "", "Agreed when approved"),
    ("TG", 11, 30, "Proposed", "C", "TG-011", "Agreed when approved"),
    ("TG", 31, 45, "Proposed", "D", "", "Agreed when approved"),
    ("TG", 46, 68, "Proposed", "D", "CE-046", "Agreed when approved"),
    ("TG", 69, 88, "Proposed", "E", "", "Agreed when approved"),
    ("TG", 89, 102, "Proposed", "E", "", "Agreed when approved"),
    ("TG", 103, 120, "Proposed", "B", "", "Agreed when approved"),
    ("TG", 121, 135, "Proposed", "D", "CPU measured first", "Agreed when approved"),
    ("TG", 136, 147, "Proposed", "B", "", "Agreed when approved"),
    ("TG", 148, 151, "Proposed", "A, F", "CE-004", "Roadmap notes on TG-148 to TG-151"),
    ("TG", 152, 152, "Proposed", "B", "", "Agreed when approved"),
]
road = open("docs/MASTER_DEVELOPMENT_ROADMAP.md", encoding="utf-8").read()
rows, section = {}, ""
for line in road.splitlines():
    if line.startswith("# "):
        section = line[2:]
    m = re.match(r"\| ((?:CE|TG)-\d{3}) \| (.*?) \|", line)
    if m:
        assert m[1] not in rows, m[1]
        rows[m[1]] = [section, m[2]]
assert len(rows) == 208, len(rows)
ADDED = [line.rstrip("\n").split("\t") for line in open("tools/roadmap/additions.tsv", encoding="utf-8") if line.strip() and not line.startswith("#")]
for pre, a, b, *rest in GROUPS:
    for n in range(a, b + 1):
        rows[f"{pre}-{n:03d}"] += [rest[0], rest[1], rest[2], "", rest[3]]
for i, idea, ws, acc, asked in ADDED:
    # TG-157 to 178 were approved with the specification
    assert i not in rows, i
    rows[i] = ["Added after the roadmap", f"{idea} ({asked})", "Approved, not started" if 157 <= int(i[3:]) <= 178 else "Proposed", ws, "", "", acc]
TOTAL = len(rows)
assert all(len(r) == 7 for r in rows.values())
for line in open("tools/roadmap/status.tsv", encoding="utf-8"):
    if line.strip() and not line.startswith("#"):
        i, st, ws, dep, ev, acc = (line.rstrip("\n").split("\t") + [""] * 6)[:6]
        r = rows[i]
        r[2] = st
        r[3], r[4], r[5], r[6] = ws or r[3], dep or r[4], ev, acc or r[6]
for i, r in rows.items():
    assert r[2] in STATUS, (i, r[2])
    if r[2] in ("Done", "Hardware-verified", "Implemented", "Built, not tried on a Tracker", "Partly done", "In progress"):
        assert r[5], f"{i}: no evidence"
LABEL = {"Done": "Released", "Built, not tried on a Tracker": "Computer-tested", "Partly done": "Partially implemented", "In progress": "In development", "Approved, not started": "Approved"}  # the owner's words, 31 Dec 2026
count = {s: sum(r[2] == s for r in rows.values()) for s in STATUS}
closed = count["Done"] + count["Deferred"] + count["Rejected"]
out = ["# Development register", "",
       f"All 208 roadmap IDs and {len(ADDED)} added later (`tools/roadmap/additions.tsv`). Made by `python3 tools/roadmap/make_register.py` from `docs/MASTER_DEVELOPMENT_ROADMAP.md` (the owner's text, never edited)",
       "and `tools/roadmap/status.tsv` (edit this one). **Search for an ID; don't read this file whole.**", "",
       "**Released** = in the published firmware, or a finished document. **Hardware-verified** = tried by Jamie on a Tracker, not published yet. **Computer-tested** = on a branch, automated or emulated tests only: never a proof for the hardware. **Implemented** = written, tests missing. **Partially implemented** = something named is missing. **Proposed** = not approved to build.", "",
       "| Status | Items |", "|---|---|"] + [f"| {LABEL.get(s, s)} | {n} |" for s, n in count.items()]
out += ["", f"**Released or closed: {closed} of {TOTAL} ({100 * closed / TOTAL:.0f} %). Computer-tested: {count['Built, not tried on a Tracker']} more ({100 * count['Built, not tried on a Tracker'] / TOTAL:.0f} %).** Partially implemented items are not counted.", "",
        "Workstreams: A upstream and performance, B files and synths, C Break Lab, D sampling and offline DSP, E sequencer and Song Mode, F tests and DSP-Lab.",
        "Decisions D1 to D8: docs/tasks/ce-1.1-assessment.md"]
last = None
for i, r in rows.items():
    if r[0] != last:
        last = r[0]
        out += ["", f"## {last}", "", "| ID | Idea | Status | WS | Depends on | Evidence or outstanding | Accepted when |", "|---|---|---|---|---|---|---|"]
    out.append(f"| {i} | {r[1]} | {LABEL.get(r[2], r[2])} | {r[3]} | {r[4]} | {r[5]} | {r[6]} |")
open("docs/DEVELOPMENT_REGISTER.md", "w", encoding="utf-8").write("\n".join(out) + "\n")
print(count, closed)
