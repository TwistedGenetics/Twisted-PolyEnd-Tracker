#!/usr/bin/env python3
"""Twisted: the stack that the CRAFTY library and bank code needs, a candidate against a baseline image.

    stack_compare.py <baseline.axf> <candidate.axf> <toolchain prefix> [roots: a regular expression of other functions]

For every function of that code: its own frame and the deepest chain of direct calls below it, read from the
disassembly (pushes and stack-pointer subtractions; a function's are all added, so a frame is never too small).
Not followed: calls through a pointer (the file system, the patch), which are the same in both images, and recursion.
Exit 1 when the candidate's deepest chain is not found or passes 6 KB.
"""
import bisect
import re
import subprocess
import sys

ROOTS = re.compile(r"crafty_library::|crafty_banks::|twCraft|\(anonymous namespace\)::(lib|mut)[A-Z]\w*\(")
LIMIT = 6144


def out(*a):
    return subprocess.run(a, check=True, capture_output=True, text=True).stdout


def regs(text):
    n = 0
    for part in text.split(","):
        part = part.strip()
        m = re.match(r"([rsd])(\d+)-[rsd](\d+)$", part)
        n += int(m[3]) - int(m[2]) + 1 if m else 1
    return n


def image(axf, tc):
    names, plain = {}, {}
    for flag, store in (([], plain), (["-C"], names)):
        for line in out(tc + "nm", "-S", *flag, axf).splitlines():
            p = line.split(" ", 3)
            if len(p) == 4 and p[2] in "TtWw" and int(p[1], 16):
                store[int(p[0], 16) & ~1] = (int(p[1], 16), p[3])
    starts, by = sorted(plain), {v[1]: a for a, v in plain.items()}

    def owner(a):
        i = bisect.bisect_right(starts, a) - 1
        return starts[i] if i >= 0 and a < starts[i] + plain[starts[i]][0] else None

    frame, calls, odd = {}, {}, set()
    for line in out(tc + "objdump", "-d", "--no-show-raw-insn", axf).splitlines():
        m = re.match(r"\s*([0-9a-f]+):\s+(\S+)\s*(.*)", line)
        if not m:
            continue
        f = owner(int(m[1], 16))
        if f is None:
            continue
        op, arg = m[2], m[3]
        size = 0
        if re.match(r"(push|stmdb|vpush)", op) and "{" in arg and (op.startswith(("push", "vpush")) or arg.startswith("sp!")):
            r = arg[arg.index("{") + 1:arg.index("}")]
            size = regs(r) * (8 if op.startswith("vpush") and r.strip().startswith("d") else 4)
        elif re.match(r"subw?(\.w)?$", op) and re.match(r"sp,", arg):
            n = re.search(r"#(\d+)", arg)
            if n:
                size = int(n[1])
            else:
                odd.add(f)
        elif re.match(r"str(\.w)?$", op) and re.search(r"\[sp, #-(\d+)\]!", arg):
            size = int(re.search(r"\[sp, #-(\d+)\]!", arg)[1])
        frame[f] = frame.get(f, 0) + size
        t = re.match(r"([0-9a-f]+)\s+<", arg)
        if t and re.match(r"(bl|b)(\.w|\.n)?$", op):
            c = owner(int(t[1], 16))
            if c is not None and c != f:
                v = re.match(r"__(.*)_veneer$", plain[c][1])
                calls.setdefault(f, set()).add(by.get(v[1], c) if v else c)
    memo = {}

    def deep(f, path=()):
        if f in memo:
            return memo[f]
        best, cut = (0, ()), False
        for c in calls.get(f, ()):
            if c in path or c == f:
                cut = True
                continue
            d = deep(c, path + (f,))
            best = max(best, d)
        r = (frame.get(f, 0) + best[0], (f,) + best[1])
        if not cut:
            memo[f] = r
        return r

    sys.setrecursionlimit(20000)
    res = {}
    for a, (_, n) in names.items():
        if a in plain and ROOTS.search(n):
            d, path = deep(a)
            res[n] = (frame.get(a, 0), d, [names[p][1].split("(")[0][-48:] if p in names else hex(p) for p in path])
    return res, {names[o][1] for o in odd if o in names and ROOTS.search(names[o][1])}


def main(a):
    global ROOTS
    if len(a) == 5:
        ROOTS = re.compile(a.pop())
    if len(a) != 4:
        print(__doc__)
        return 2
    worst = []
    for what, axf in (("baseline", a[1]), ("candidate", a[2])):
        res, odd = image(axf, a[3])
        if not res:
            print(f"{what}: none of the functions found: not a valid result")
            return 1
        top = sorted(res.items(), key=lambda x: -x[1][1])
        print(f"{what}: {len(res)} functions; deepest chain {top[0][1][1]} B")
        for n, (own, d, path) in top[:6]:
            print(f"  {d:6d} B (own {own}) {n[:110]}")
        print("         " + " > ".join(top[0][1][2])[:600])
        if odd:
            print("  variable frames:", sorted(odd)[:5])
        worst.append(top[0][1][1])
    print(f"change {worst[1] - worst[0]:+d} B")
    print("STACK COMPARE " + ("OK" if worst[1] <= LIMIT else "OVER 6 KB"))
    return 0 if worst[1] <= LIMIT else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
