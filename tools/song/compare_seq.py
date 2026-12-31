#!/usr/bin/env python3
"""The sequencer of an earlier version against this tree's: random projects, note for note (TG-069).
compare_seq.py [commit = 80ecf07f] [projects = 1000]"""
import subprocess, sys, tempfile, pathlib
from concurrent.futures import ThreadPoolExecutor
here = pathlib.Path(__file__).resolve().parent; root = here.parent.parent
base = sys.argv[1] if len(sys.argv) > 1 else "80ecf07f"; count = int(sys.argv[2]) if len(sys.argv) > 2 else 1000
with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d); (d / "old").mkdir()
    tar = subprocess.run(["git", "-C", str(root), "archive", base, "core", "util", "synth", "platforms/imx/source"], stdout=subprocess.PIPE, check=True).stdout
    subprocess.run(["tar", "-x", "-C", str(d / "old")], input=tar, check=True)
    for tree, out in ((d / "old", "a"), (root, "b")):
        subprocess.run(["bash", str(here / "build_seq.sh"), str(tree), str(d / out), str(here / "seq_trace.cpp")], check=True, stderr=subprocess.DEVNULL)
    def one(n):
        r = [subprocess.run([str(d / x), "random", str(n // 2 + 1), str(n % 2)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60) for x in "ab"]
        return r[0].returncode == 0 == r[1].returncode and r[0].stdout == r[1].stdout, r[0].stdout.count(b" on ") + r[0].stdout.count(b" mon ")
    with ThreadPoolExecutor() as pool: results = list(pool.map(one, range(count)))
bad = [n for n, (same, _) in enumerate(results) if not same]
print(f"{count} random projects, {sum(n for _, n in results)} notes: {len(bad)} differ from {base}", bad[:10])
sys.exit(1 if bad or not sum(n for _, n in results) else 0)
