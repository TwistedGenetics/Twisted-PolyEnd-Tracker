#!/usr/bin/env python3
"""Have the other versions moved on since the Tracker ports were made?

    python3 tools/check_ports.py                 the report
    python3 tools/check_ports.py --markdown F    the report as a page, for GitHub
    python3 tools/check_ports.py --refresh warp  take the newest original into the port (then build and test it)
    python3 tools/check_ports.py --accept warp   the newest originals were looked at: count from here

Needs git and Python 3, nothing else. Changes only this folder; never writes to the other repos.
"""
import argparse, json, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILE = os.path.join(HERE, "ports.json")
BASE = os.environ.get("PORTS_BASE", "https://github.com/")
cache = tempfile.mkdtemp()


def git(repo, *args, ok=False):
    where = os.path.join(cache, repo.replace("/", "_"))
    if not os.path.isdir(where):
        r = subprocess.run(["git", "clone", "-q", "--bare", "--filter=blob:none", BASE + repo, where], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(f"can't read {repo}: {r.stderr.strip()[-200:]}")
    r = subprocess.run(["git", "-C", where, *args], capture_output=True, text=True)
    if r.returncode and not ok:
        raise RuntimeError(f"{repo}: git {args[0]}: {r.stderr.strip()[-200:]}")
    return None if r.returncode else r.stdout


def newest(repo, v):
    out = git(repo, "rev-parse", "--verify", "-q", "refs/heads/" + v["branch"], ok=True)
    return out.strip() if out else None


def look(port, v):
    """-> (state, commits that matter, newest commit)"""
    repo, head = port["repo"], newest(port["repo"], v)
    if not head:
        return "BRANCH GONE", [f"'{v['branch']}' no longer exists: merged or renamed? Update ports.json"], None
    if v["commit"] is None:
        return "NOT PORTED", [], head
    if git(repo, "cat-file", "-e", v["commit"] + "^{commit}", ok=True) is None:
        return "HISTORY REWRITTEN", [f"{v['commit'][:7]} is gone; compare by hand"], head
    changed = [p for p in git(repo, "diff", "--name-only", v["commit"], head, "--", *v["sound"], *v["controls"]).splitlines()]
    inside = lambda p, paths: any(p == q or p.startswith(q + "/") for q in paths)
    sound = [p for p in changed if inside(p, v["sound"])]
    if not changed:
        return "UP TO DATE", [], head
    log = git(repo, "log", "--format=%h %ad  %s", "--date=format:%d %b", v["commit"] + ".." + head, "--", *(sound or changed)).splitlines()
    return ("SOUND CHANGED" if sound else "CONTROLS CHANGED"), log + ["files: " + ", ".join(os.path.basename(p) for p in (sound or changed))], head


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--markdown"); a.add_argument("--accept"); a.add_argument("--refresh"); a.add_argument("--strict", action="store_true")
    a = a.parse_args()
    data = json.load(open(FILE)); pick = a.accept or a.refresh
    if pick:
        port = next((p for p in data["ports"] if p["id"] == pick), None)
        if not port:
            sys.exit("no such port; use one of: " + ", ".join(p["id"] for p in data["ports"]))
        for v in port["versions"]:
            head = newest(port["repo"], v)
            if not head:
                sys.exit(f"{port['name']}: branch '{v['branch']}' is gone")
            if a.refresh:
                if not v.get("copy"):
                    continue
                for src, dst in v["copy"].items():
                    open(os.path.join(HERE, dst), "w", newline="").write(git(port["repo"], "show", f"{head}:{src}"))
                    print("took", src, "from", head[:7])
            v["commit"] = head
        if a.refresh and not any(v.get("copy") for v in port["versions"]):
            sys.exit(f"{port['name']} holds no copies to refresh; it needs work by hand")
        json.dump(data, open(FILE, "w"), indent=2); print(port["name"], "now counts from the newest version" + (". Next: tools/build.py, then test/test_ports.py" if a.refresh else ""))
        return 0
    rows, behind = [], 0
    for port in data["ports"]:
        for v in port["versions"]:
            try:
                state, log, head = look(port, v)
            except RuntimeError as e:
                state, log, head = "COULDN'T CHECK", [str(e)], None
            if state not in ("UP TO DATE", "NOT PORTED"):
                behind += 1
            last = git(port["repo"], "log", "-1", "--format=%h, %ad", "--date=format:%d %b %Y", head, "--", *v["sound"]).strip() if head else "?"
            rows.append((port["name"], v["name"], state, last, log))
    width = max(len(r[0]) for r in rows)
    for n, v, state, last, log in rows:
        print(f"{n:<{width}}  {v:<20} {state:<18} sound last changed {last}")
        for line in log:
            print(" " * (width + 4) + line)
    end = "Nothing to update." if not behind else f"{behind} to look at."
    print("\n" + end)
    if a.markdown:
        with open(a.markdown, "w") as f:
            f.write("# Tracker ports against the other versions\n\n| Port | Other version | State | Sound last changed |\n|---|---|---|---|\n")
            for n, v, state, last, log in rows:
                f.write(f"| {n} | {v} | {'**' + state + '**' if state not in ('UP TO DATE', 'NOT PORTED') else state.lower()} | {last} |\n")
            for n, v, state, last, log in rows:
                if log:
                    f.write(f"\n**{n}, {v}: {state.lower()}**\n" + "".join("- " + x.replace("|", "/") + "\n" for x in log))
            f.write("\n" + end + "\n")
    return 1 if a.strict and behind else 0


if __name__ == "__main__":
    sys.exit(main())
