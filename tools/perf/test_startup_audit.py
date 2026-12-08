#!/usr/bin/env python3
"""Self-test of the start-up audit's constructor trace (review 06, item 4).

Feeds the trace hand-written disassembly in objdump's format: constructors that only store a pointer to
external RAM (must pass) and constructors that write it, directly, through movw/movt, or by handing the
address to a call (must be caught). Runs on the build machine; complements the deliberately defective
firmware images built on test/ir-013-audit-selftest.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from startup_audit import ext_uses, trace_constructor  # noqa: E402

BASE, END = 0x80000000, 0x84000000
CASES = [
    # name, expect (accessed, passed, taken-only), disassembly
    ("pointer stored in an internal RAM object (as v1.20.1 does)", (0, 0, 1), """
600a1000:	4b02      	ldr	r3, [pc, #8]	; (600a100c <x+0xc>)
600a1002:	4a03      	ldr	r2, [pc, #12]	; (600a1010 <x+0x10>)
600a1004:	631a      	str	r2, [r3, #48]	; 0x30
600a1006:	4770      	bx	lr
600a100c:	20001234 	.word	0x20001234
600a1010:	83cf9d30 	.word	0x83cf9d30
"""),
    ("direct store into external RAM", (1, 0, 0), """
600a2000:	4b02      	ldr	r3, [pc, #8]	; (600a200c <y+0xc>)
600a2002:	2200      	movs	r2, #0
600a2004:	601a      	str	r2, [r3, #0]
600a2006:	4770      	bx	lr
600a200c:	80002fa0 	.word	0x80002fa0
"""),
    ("external RAM address handed to memcpy (the IR-013 constructor)", (1, 1, 0), """
600b3310:	b510      	push	{r4, lr}
600b3312:	4c07      	ldr	r4, [pc, #28]	; (600b3330 <c+0x20>)
600b3314:	2220      	movs	r2, #32
600b3316:	4907      	ldr	r1, [pc, #28]	; (600b3334 <c+0x24>)
600b3318:	f104 0030 	add.w	r0, r4, #48	; 0x30
600b331c:	f000 f80c 	bl	600b3338 <__memcpy_veneer>
600b3320:	2000      	movs	r0, #0
600b3326:	e9c4 0114 	strd	r0, r1, [r4, #80]	; 0x50
600b3330:	80002fa0 	.word	0x80002fa0
600b3334:	6021f000 	.word	0x6021f000
"""),
    ("address built with movw/movt, then written", (1, 0, 0), """
600a4000:	f642 73a0 	movw	r3, #12192	; 0x2fa0
600a4004:	f2c8 0300 	movt	r3, #32768	; 0x8000
600a4008:	2200      	movs	r2, #0
600a400a:	601a      	str	r2, [r3, #0]
"""),
    ("address only passed to a function", (0, 1, 0), """
600a5000:	4801      	ldr	r0, [pc, #4]	; (600a5008 <z+0x8>)
600a5002:	f000 b801 	bl	600a6000 <fill>
600a5008:	80100000 	.word	0x80100000
"""),
    ("register reused before the store: not an access", (0, 0, 1), """
600a7000:	4b02      	ldr	r3, [pc, #8]	; (600a700c <w+0xc>)
600a7002:	4a03      	ldr	r2, [pc, #12]	; (600a7010 <w+0x10>)
600a7004:	6013      	str	r3, [r2, #0]
600a7006:	2300      	movs	r3, #0
600a7008:	6053      	str	r3, [r2, #4]
600a700c:	80100000 	.word	0x80100000
600a7010:	20002000 	.word	0x20002000
"""),
    ("internal RAM only", (0, 0, 0), """
600a8000:	4b01      	ldr	r3, [pc, #4]	; (600a8008 <v+0x8>)
600a8002:	2200      	movs	r2, #0
600a8004:	601a      	str	r2, [r3, #0]
600a8008:	20200010 	.word	0x20200010
"""),
]

CASES.append(("address in r0 at a tail call (branch to another function's entry)", (0, 1, 0), """
600a9000:	4801      	ldr	r0, [pc, #4]	; (600a9008 <t+0x8>)
600a9002:	f000 b801 	b.w	600a6000 <twDefectFill>
600a9008:	80100000 	.word	0x80100000
"""))
CASES.append(("branch inside the same function is not a call", (0, 0, 1), """
600aa000:	4802      	ldr	r0, [pc, #8]	; (600aa00c <u+0xc>)
600aa002:	e7fe      	b.n	600aa002 <u+0x2>
600aa00c:	80100000 	.word	0x80100000
"""))

failed = 0
for name, expect, text in CASES:
    acc, pas, tak = ext_uses(text, BASE, END)
    got = (min(len(acc), 1), min(len(pas), 1), min(len(tak), 1))
    ok = got == expect
    failed += 0 if ok else 1
    print("%s  %s  (accessed, passed, pointer-only) = %s%s" % ("ok  " if ok else "FAIL", name, got,
                                                               "" if ok else ", expected %s" % (expect,)))
# Following calls: the constructor itself is clean; a function it calls (two levels down, the second
# through a tail call) writes external RAM. This is the shape the first defective-image run missed.
FAKE = {
    0x600b0000: ("ctor", """
600b0000:	b508      	push	{r3, lr}
600b0002:	f000 f805 	bl	600b0010 <helper>
600b0006:	bd08      	pop	{r3, pc}
"""),
    0x600b0010: ("helper", """
600b0010:	2000      	movs	r0, #0
600b0012:	f000 b805 	b.w	600b0020 <fill.constprop.0>
"""),
    0x600b0020: ("fill.constprop.0", """
600b0020:	4b01      	ldr	r3, [pc, #4]	; (600b0028 <fill.constprop.0+0x8>)
600b0022:	6018      	str	r0, [r3, #0]
600b0024:	4770      	bx	lr
600b0028:	80200000 	.word	0x80200000
"""),
}
n, found, _ = trace_constructor(0x600b0000, lambda a: FAKE.get(a & ~1, (None, "")), BASE, END)
ok = any(k == "ACCESSES" and via == "fill.constprop.0" for k, v, via in found)
failed += 0 if ok else 1
print("%s  write in a function two calls down, reached by a tail call  -> %s" % ("ok  " if ok else "FAIL", found))
NCASES = len(CASES) + 1
if os.environ.get("TW_SELFTEST_BREAK") == "audit":
    print("FAIL  deliberate failure for the CI self-test")
    failed += 1
print("startup audit self-test: %d cases, %d failed" % (NCASES, failed))
sys.exit(1 if failed else 0)
