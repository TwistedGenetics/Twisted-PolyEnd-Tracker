#!/usr/bin/env python3
"""IR-013 start-up audit of an i.MX firmware image (.axf).

The reset handler copies .data and zeroes .bss for every memory region, then runs the
C++ static constructors, and only then calls main(). The SDRAM controller is set up
inside main() (BOARD_InitBootPeripherals). So nothing may touch external RAM before
main():

  1. .bss_RAM4 and .data_RAM4 (external RAM) must be empty;
  2. no static constructor may refer to an external RAM address.

Reports only; nothing here changes the firmware.
Usage: startup_audit.py <toolchain-prefix> <image.axf> [--strict]
Exit status with --strict: 0 = pass, 1 = fail.
"""
import re
import subprocess
import sys


def run(*cmd):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    tc, axf = sys.argv[1], sys.argv[2]
    strict = "--strict" in sys.argv
    problems = []

    # ---- sections
    sections = {}
    for line in run(tc + "size", "-A", "-x", axf).splitlines():
        m = re.match(r"^(\S+)\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s*$", line)
        if m:
            sections[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    print("image: %s" % axf)
    print("\n== external RAM sections (size, address)")
    ext_base = None
    for name in (".data_RAM4", ".bss_RAM4", ".noinit_RAM4"):
        size, addr = sections.get(name, (0, 0))
        present = name in sections
        print("  %-14s size %10d  addr 0x%08x%s" % (name, size, addr, "" if present else "  (not in image)"))
        if name == ".noinit_RAM4" and present:
            ext_base = addr & 0xF0000000
    if ext_base is None:
        print("  no external RAM in this image: nothing to audit")
        return 0
    ext_end = ext_base + 0x04000000
    for name in (".data_RAM4", ".bss_RAM4"):
        size = sections.get(name, (0, 0))[0]
        if size:
            problems.append("%s is %d bytes: the reset handler writes it before the SDRAM controller is set up"
                            % (name, size))

    # ---- symbols
    syms = []  # (addr, size, type, name)
    for line in run(tc + "nm", "-S", "-C", "--defined-only", axf).splitlines():
        p = line.split(None, 3)
        if len(p) == 4 and len(p[2]) == 1:
            try:
                syms.append((int(p[0], 16), int(p[1], 16), p[2], p[3]))
            except ValueError:
                pass
    by_addr = {}
    for a, s, t, n in syms:
        if t in "tTwW":
            by_addr.setdefault(a & ~1, n)

    print("\n== symbols in external RAM .bss / .data (written by the reset handler)")
    count = 0
    for name in (".bss_RAM4", ".data_RAM4"):
        size, addr = sections.get(name, (0, 0))
        if not size:
            continue
        for a, s, t, n in sorted(syms):
            if addr <= a < addr + size:
                print("  0x%08x %7d %s %s" % (a, s, t, n))
                count += 1
    if not count:
        print("  none")

    # ---- the reset handler's section table
    print("\n== reset handler tables")
    table = {}
    for line in run(tc + "nm", axf).splitlines():
        p = line.split()
        if len(p) == 3 and p[2] in ("__data_section_table", "__data_section_table_end", "__bss_section_table",
                                     "__bss_section_table_end"):
            table[p[2]] = int(p[0], 16)

    def words(start, end):
        out = []
        dump = run(tc + "objdump", "-s", "--start-address=0x%x" % start, "--stop-address=0x%x" % end, axf)
        for line in dump.splitlines():
            m = re.match(r"^\s*([0-9a-f]+)\s+((?:[0-9a-f]{8}\s?)+)", line)
            if m:
                for w in m.group(2).split():
                    out.append(int.from_bytes(bytes.fromhex(w), "little"))
        return out

    if len(table) == 4:
        d = words(table["__data_section_table"], table["__data_section_table_end"])
        for i in range(0, len(d) - 2, 3):
            where = "  <-- external RAM" if ext_base <= d[i + 1] < ext_end and d[i + 2] else ""
            print("  copy  %8d bytes  from 0x%08x to 0x%08x%s" % (d[i + 2], d[i], d[i + 1], where))
        b = words(table["__bss_section_table"], table["__bss_section_table_end"])
        for i in range(0, len(b) - 1, 2):
            where = "  <-- external RAM" if ext_base <= b[i] < ext_end and b[i + 1] else ""
            print("  zero  %8d bytes  at   0x%08x%s" % (b[i + 1], b[i], where))
    else:
        print("  section table symbols not found")

    # ---- static constructors
    print("\n== static constructors (.init_array, run before main)")
    ctors = []
    for sec in (".preinit_array", ".init_array"):
        if sec in sections:
            size, addr = sections[sec]
            ctors += words(addr, addr + size)
    if not ctors:
        # the array may sit inside .text; find it by its symbols
        lim = {}
        for line in run(tc + "nm", axf).splitlines():
            p = line.split()
            if len(p) == 3 and p[2] in ("__preinit_array_start", "__init_array_end"):
                lim[p[2]] = int(p[0], 16)
        if len(lim) == 2 and lim["__init_array_end"] > lim["__preinit_array_start"]:
            ctors = words(lim["__preinit_array_start"], lim["__init_array_end"])
    print("  %d entries" % len(ctors))

    disasm_cache = {}

    def disasm(addr):
        name = by_addr.get(addr & ~1)
        if name is None:
            return None, ""
        if name not in disasm_cache:
            size = next((s for a, s, t, n in syms if (a & ~1) == (addr & ~1) and s), 0)
            if not size:
                disasm_cache[name] = ""
            else:
                disasm_cache[name] = run(tc + "objdump", "-d", "--start-address=0x%x" % (addr & ~1),
                                         "--stop-address=0x%x" % ((addr & ~1) + size), axf)
        return name, disasm_cache[name]

    def ext_refs(text):
        """External RAM addresses a function builds: literal-pool words and movw/movt pairs."""
        refs = set()
        low = {}
        for line in text.splitlines():
            m = re.search(r"\.word\s+0x([0-9a-f]{8})", line)
            if m:
                v = int(m.group(1), 16)
                if ext_base <= v < ext_end:
                    refs.add(v)
                continue
            m = re.search(r"\bmovw\s+(\w+),\s*#(\d+)", line)
            if m:
                low[m.group(1)] = int(m.group(2))
                continue
            m = re.search(r"\bmovt\s+(\w+),\s*#(\d+)", line)
            if m:
                v = (int(m.group(2)) << 16) | low.get(m.group(1), 0)
                if ext_base <= v < ext_end:
                    refs.add(v)
        return refs

    def sym_at(v):
        best = None
        for a, s, t, n in syms:
            if a <= v < a + max(s, 1):
                best = n
        return best or "?"

    flagged = 0
    for c in ctors:
        name, text = disasm(c)
        if name is None:
            continue
        found = {}
        for v in ext_refs(text):
            found[v] = name
        # one level of direct calls
        for m in re.finditer(r"\bbl\s+([0-9a-f]+)\s+<", text):
            cname, ctext = disasm(int(m.group(1), 16))
            if cname:
                for v in ext_refs(ctext):
                    found.setdefault(v, cname)
        if found:
            flagged += 1
            for v, via in sorted(found.items()):
                print("  %s\n      refers to external RAM 0x%08x (%s)%s"
                      % (name, v, sym_at(v), "" if via == name else " via " + via))
    if flagged:
        problems.append("%d static constructor(s) refer to external RAM (they run before main)" % flagged)
    else:
        print("  none refers to an external RAM address (constructor bodies and their direct calls)")

    print("\n== verdict")
    if problems:
        for p in problems:
            print("  FAIL: " + p)
        print("  startup audit: FAIL")
        return 1 if strict else 0
    print("  startup audit: PASS (nothing in this image touches external RAM before main, as far as this audit sees)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
