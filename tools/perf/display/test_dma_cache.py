#!/usr/bin/env python3
"""Twisted (TWP-086): the display's DMA against a write-back data cache (dma_cache_test.cpp). [git ref]: that version's driver,
which must fail, as v1.23.0 (29d76f2c) did on the Tracker."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
ref = sys.argv[1] if len(sys.argv) > 1 else None
def text(p): return subprocess.check_output(["git", "-C", ROOT, "show", f"{ref}:{p}"], text=True) if ref else open(f"{ROOT}/{p}").read()
with tempfile.TemporaryDirectory() as d:
    edma = open(ROOT + "/platforms/imx/drivers/fsl_edma.c").read()
    fn = lambda n: re.search(r"(?ms)^void " + n + r"\(.*?^\}", edma).group(0)
    open(d + "/edma_functions.h", "w").write("\n".join(fn(n) for n in ("EDMA_TcdReset", "EDMA_TcdSetTransferConfig", "EDMA_InstallTCD")).replace("tcd != NULL", "true").replace("(uint32_t)nextTcd", "(uint32_t)(uintptr_t)nextTcd").replace("(uint32_t)tcd ", "(uint32_t)(uintptr_t)tcd "))
    bus = text("platforms/imx/source/Drivers/SpiBus.cpp")
    bus = re.sub(r'(?m)^#include.*$|^extern volatile uint32_t msTicks;$', "", bus).replace("SpiBus spiBus4;", "SpiBus spiBus4;", 1)
    bus = re.sub(r"\(uint32_t\)(&|data|\(data|next\b|writeTcds|writeFrameCommands)", r"(uint32_t)(uintptr_t)\1", bus)
    bus = bus.replace("__BSS(SRAM_OC) uint32_t writeFrameCommands", "__BSS(SRAM_OC) Cell<uint32_t> writeFrameCommands")  # through the cache
    open(d + "/SpiBus_under_test.cpp", "w").write(bus)
    head = re.sub(r'(?m)^#include.*$|^#pragma once', "", text("platforms/imx/source/Drivers/SpiBus.h"))
    open(d + "/generated_stubs.h", "w").write(open(ROOT + "/tools/perf/display/chip_stubs.h").read() + head)
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-w", "-no-pie", "-fno-pie", "-I" + d, ROOT + "/tools/perf/display/dma_cache_test.cpp", "-o", d + "/t"])
    r = subprocess.call([d + "/t"] + (["--old"] if ref else []))
    print(("ok: that version fails, as it did on the Tracker" if r == 0 else "FAIL: that version should fail") if ref else ("ok" if r == 0 else "FAIL"))
    sys.exit(r)
