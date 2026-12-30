#!/usr/bin/env python3
"""A project with 4, 8 or 12 tracks (CE-047), played by the firmware's sequencer: hidden tracks are silent, samples and MIDI,
and with nothing on the visible tracks there is nothing to hear at all."""
import pathlib, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
here = pathlib.Path(__file__).resolve().parent; root = here.parent.parent
with tempfile.TemporaryDirectory() as d:
    exe = d + "/t"
    subprocess.run(["bash", str(here / "build_seq.sh"), str(root), exe, str(here / "seq_trace.cpp"), "-DMAX_TRACKS"], check=True, stderr=subprocess.DEVNULL)
    def notes(n, *more):
        r = subprocess.run([exe, "random", str(n), "0", *more], capture_output=True, text=True, timeout=60)
        assert r.returncode == 0, r.stderr
        return [l.split() for l in r.stdout.splitlines() if " on " in l or " mon " in l]
    def one(n):
        out = []
        for t in (4, 8, 12):
            a, b = notes(n, str(t)), notes(n, str(t), "hidden")
            out.append((len(a), sum(l[1] == "on" and int(l[2]) >= t for l in a), len(b), len(notes(n, "16"))))
        return out
    with ThreadPoolExecutor() as pool: rows = [r for x in pool.map(one, range(1, 201)) for r in x]
heard, wrong, ghosts, full = (sum(r[i] for r in rows) for i in range(4))
print(f"600 random projects with 4, 8 or 12 tracks: {heard} notes (16 tracks: {full}); {wrong} from hidden sample tracks, {ghosts} with empty visible tracks")
sys.exit(not (0 < heard < full and wrong == 0 and ghosts == 0))
