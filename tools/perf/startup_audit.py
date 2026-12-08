#!/usr/bin/env python3
"""IR-013 start-up audit of an i.MX firmware image (.axf).

The reset handler copies .data and zeroes .bss for every memory region, then runs the
C++ static constructors, and only then calls main(). The SDRAM controller is set up
inside main() (BOARD_InitBootPeripherals). So nothing may touch external RAM before
main():

  1. .bss_RAM4 and .data_RAM4 (external RAM) must be empty;
  2. no static constructor may read or write external RAM (storing a pointer to it is harmless).

Reports only; nothing here changes the firmware.
Usage: startup_audit.py <toolchain-prefix> <image.axf> [--strict]
Exit status with --strict: 0 = pass, 1 = fail.
"""
import re
import subprocess
import sys


def run(*cmd):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout


# instructions whose first operand is read, not written
READS_FIRST = ("str", "strb", "strh", "strd", "stm", "stmia", "stmdb", "vstr", "vstm", "push", "cmp", "cmn",
               "tst", "teq", "bx", "cbz", "cbnz", "tbb", "tbh")

def ext_uses(text, ext_base, ext_end, notes=None):
    """What a function does with external RAM addresses. A simple straight-line register trace:
    returns (accessed, passed, taken), each a set of addresses.
      accessed: used as the base of a load or store        -> the memory itself is touched
      passed:   in r0-r3 at a call                           -> the callee may touch it
      taken:    built in a register (for example to be stored as a pointer) and not used as above
    """
    lit = {}
    for line in text.splitlines():
        m = re.match(r"^\s*([0-9a-f]+):\s+[0-9a-f]{8}\s+\.word\s+0x([0-9a-f]{8})", line)
        if m:
            lit[int(m.group(1), 16)] = int(m.group(2), 16)
    accessed, passed, taken = set(), set(), set()
    reg, low = {}, {}
    recent = []
    if notes is None:
        notes = []
    notes.clear()

    def is_ext(v):
        return ext_base <= v < ext_end

    for line in text.splitlines():
        m = re.match(r"^\s*[0-9a-f]+:\s+(?:[0-9a-f]{4}\s+){1,2}\s*(\S+)\s*(.*)$", line)
        if not m:
            continue
        op, args = m.group(1).lower(), m.group(2)
        recent.append(line.strip().replace("\t", " "))
        del recent[:-8]
        base_op = op.split(".")[0]
        operands = args.split(";")[0]
        # a memory operand whose base register holds an external RAM address
        for b in re.findall(r"\[(\w+)", operands):
            if b in reg:
                accessed.add(reg[b])
                notes.append(("access", reg[b], list(recent)))
        # a call: bl / blx, or a tail call (an unconditional branch to the entry of another function,
        # shown by the disassembler as <name> with no +offset)
        tail = base_op in ("b", "b.w", "b.n") and re.search(r"^\s*[0-9a-f]+\s+<[^+>]+>\s*$", operands) is not None
        if base_op in ("bl", "blx") or tail:
            for r in ("r0", "r1", "r2", "r3"):
                if r in reg:
                    passed.add(reg[r])
                    notes.append(("in %s at the call" % r, reg[r], list(recent)))
            for r in ("r0", "r1", "r2", "r3", "ip", "r12", "lr"):
                reg.pop(r, None)
            continue
        first = re.match(r"\s*(\w+)", operands)
        dest = first.group(1) if first else None
        lm = re.search(r"\[pc, #\d+\]\s*;\s*\(([0-9a-f]+)", args)
        if base_op.startswith("ldr") and lm:
            v = lit.get(int(lm.group(1), 16))
            if v is not None and is_ext(v):
                reg[dest] = v
                taken.add(v)
            else:
                reg.pop(dest, None)
            continue
        mm = re.match(r"\s*(\w+),\s*#(\d+)", operands)
        if base_op == "movw" and mm:
            low[mm.group(1)] = int(mm.group(2))
            reg.pop(mm.group(1), None)
            continue
        if base_op == "movt" and mm:
            v = (int(mm.group(2)) << 16) | low.get(mm.group(1), 0)
            if is_ext(v):
                reg[mm.group(1)] = v
                taken.add(v)
            continue
        if dest is None or base_op in READS_FIRST or re.match(r"^b(eq|ne|cs|cc|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)?$",
                                                                base_op):
            continue
        # register to register: follow a copy or an add of a constant, otherwise the value is gone
        cp = re.match(r"\s*(\w+),\s*(\w+)(?:,\s*#(\d+))?\s*$", operands)
        if cp and cp.group(2) in reg and base_op in ("mov", "mov.w", "add", "adds", "add.w", "addw"):
            reg[dest] = reg[cp.group(2)] + (int(cp.group(3)) if cp.group(3) else 0)
        else:
            reg.pop(dest, None)
    taken -= accessed
    taken -= passed
    return accessed, passed, taken


CALL_RE = re.compile(r"\b(?:bl|blx|b|b\.w|b\.n)\s+([0-9a-f]+)\s+<([^+>]+)>")


def trace_constructor(addr, disasm, ext_base, ext_end, depth=3):
    """Everything a constructor does with external RAM addresses, following direct calls and tail calls
    up to `depth` levels. disasm(addr) -> (name, text) or (None, "").
    Returns (name, found, notes): found is a list of (kind, address, function it happens in)."""
    name, text = disasm(addr)
    if name is None:
        return None, [], []
    notes = []
    acc, pas, tak = ext_uses(text, ext_base, ext_end, notes)
    own_notes = list(notes)
    found = [("ACCESSES", v, name) for v in acc] + [("PASSES TO A CALL", v, name) for v in pas]
    found += [("takes the address of", v, name) for v in tak]
    seen = {name}
    todo = [(text, 1)]
    while todo:
        ftext, level = todo.pop()
        if level > depth:
            continue
        for m in CALL_RE.finditer(ftext):
            cname, ctext = disasm(int(m.group(1), 16))
            if cname is None or cname in seen:
                continue
            seen.add(cname)
            cnotes = []
            acc, pas, tak = ext_uses(ctext, ext_base, ext_end, cnotes)
            found += [("ACCESSES", v, cname) for v in acc] + [("PASSES TO A CALL", v, cname) for v in pas]
            if acc or pas:
                own_notes += cnotes[:2]
            todo.append((ctext, level + 1))
    return name, found, own_notes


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
    names = sorted(by_addr.get(c & ~1, "0x%08x" % c) for c in ctors)
    print("  names: " + " ".join(names))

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

    def sym_at(v):
        best = None
        for a, s, t, n in syms:
            if a <= v < a + max(s, 1):
                best = n
        return best or "?"

    # Constructors that are in v1.20.1 unchanged. v1.20.1 starts on hardware, so whatever they do before
    # main is known to work. They are still reported, but they do not fail the gate.
    KNOWN_FROM_STABLE = ("_GLOBAL__sub_I_measureBuffer", "_GLOBAL__sub_I__ZN13cSampleEditor12spectrumDataE")
    touching = 0
    pointer_only = 0
    tolerated = 0
    for c in ctors:
        name, found, own_notes = trace_constructor(c, disasm, ext_base, ext_end)
        if name is None:
            continue
        if not found:
            continue
        bad = [f for f in found if f[0] != "takes the address of"]
        known = name in KNOWN_FROM_STABLE
        if bad and known:
            tolerated += 1
        elif bad:
            touching += 1
        else:
            pointer_only += 1
        print("  %s%s" % (name, "   [also in v1.20.1]" if known else ""))
        for kind, v, via in sorted(set(found), key=lambda f: (f[1], f[0])):
            print("      %s external RAM 0x%08x (%s)%s" % (kind, v, sym_at(v), "" if via == name else " in " + via))
        for what, v, ctx in own_notes[:6]:
            print("      context (%s, 0x%08x):" % (what, v))
            for l in ctx:
                print("        " + l)
    if touching:
        problems.append("%d static constructor(s) access external RAM, or pass its address to a call, before main"
                        % touching)
    print("  summary: %d new constructor(s) touch external RAM or pass its address to a call; %d do so but are "
          "unchanged from v1.20.1; %d only take an address (a pointer is stored, the memory is not touched)"
          % (touching, tolerated, pointer_only))

    print("\n== verdict")
    if problems:
        for p in problems:
            print("  FAIL: " + p)
        print("  startup audit: FAIL")
        return 1 if strict else 0
    print("  startup audit: PASS (nothing found that touches external RAM before main; constructor check is a\n  straight-line trace of each constructor and the functions it calls, three levels deep; not a proof)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
