#!/usr/bin/env python3
"""Twisted, TWP-081: Auto Slice's detector reads a streamed sample in pieces. It has to find the same slices as in memory, stay
inside the file manager's buffer, and stop when the card can't be read."""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAIN = r'''
#include "mtSliceDetector.cpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
std::vector<int16_t> card; bool broken = false; uint32_t widest = 0; long reads = 0;
uint8_t externalRamFileManagerBuffL[READ_WRITE_BUFOR_SIZE];
bool VoiceStreamManager::readInstrumentFramesBlocking(int, int, uint32_t from, uint32_t n, int16_t* d)
{ if (broken) return false; if (n > widest) widest = n; reads++; for (uint32_t i = 0; i < n; i++) d[i] = from + i < card.size() ? card[from + i] : 0; return true; }
VoiceStreamManager voiceStreamManager;
struct Result { uint16_t s[48] = {}; uint8_t n = 0; };
static Result go(bool streamed, long* steps = nullptr) { Result r; std::vector<int16_t> x = card; x.resize(x.size() + 20000); mtSliceDetector d; d.start(streamed ? nullptr : x.data(), card.size(), r.s, &r.n, streamed ? 3 : -1); long k = 0; while (d.getState() && k < 100000) { d.update(); k++; } if (steps) *steps = k; return r; }
int main() { srand(5); int failed = 0, slices = 0;
  for (int t = 0; t < 300; t++) { card.assign(12000 + rand() % 400000, 0); int gap = 3000 + rand() % 40000; for (size_t i = 0; i < card.size(); i++) card[i] = (int16_t)((rand() % 24000 - 12000) * exp(-(double)(i % gap) / (500 + t * 20))); 
    Result a = go(false), b = go(true); slices += a.n; if (a.n != b.n || memcmp(a.s, b.s, sizeof a.s)) failed++; }
  printf("%s  300 samples, %d slices: the same streamed as in memory\n", failed ? "FAIL" : "ok  ", slices);
  const bool fits = widest * 2 <= sizeof externalRamFileManagerBuffL; printf("%s  widest read %u samples fits the buffer\n", fits ? "ok  " : "FAIL", widest); failed += !fits;
  broken = true; long steps; go(true, &steps); printf("%s  card error: stops at once\n", steps == 1 ? "ok  " : "FAIL"); failed += steps != 1;
  printf("auto slice: %d failed\n", failed); return failed != 0; }
'''
STUBS = {"mtStructs.h": "#pragma once\n#include <cstdint>\nconstexpr int MAX_SLICE_NUMBER = 48, MAX_16BIT = 65535;\n",
         "VoiceStreamManager.h": "#pragma once\n#include <cstdint>\nstruct VoiceStreamManager { bool readInstrumentFramesBlocking(int, int, uint32_t, uint32_t, int16_t*); };\nextern VoiceStreamManager voiceStreamManager;\n",
         "fileTransfer.h": "#define READ_WRITE_BUFOR_SIZE 32640\n", "cr_section_macros.h": "#define __NOINIT(x)\n"}
with tempfile.TemporaryDirectory() as d:
    for name, text in STUBS.items(): open(os.path.join(d, name), "w").write(text)
    for name in ("mtSliceDetector.cpp", "mtSliceDetector.h"): open(os.path.join(d, name), "w").write(open(os.path.join(ROOT, "core/source", name), encoding="utf-8").read())
    open(d + "/t.cpp", "w").write(MAIN)
    subprocess.check_call(["g++", "-std=c++20", "-O1", "-w", "-fsanitize=address", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
