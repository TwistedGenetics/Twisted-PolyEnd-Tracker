#!/usr/bin/env python3
"""Twisted, TWP-081 and TWP-089: Slice Auto finds the hits of fast breaks. A streamed sample is read in pieces: the same slices as
in memory, inside the file manager's buffer, a few reads at a time; when the card can't be read, the old slices stay."""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAIN = r'''
#include "mtSliceDetector.cpp"
#include <cstdint>
uint8_t externalRamFileManagerBuffL[READ_WRITE_BUFOR_SIZE];
#define main breakCoreMain
#include "test_break_core.cpp"
#undef main
V card; bool broken = false; uint32_t widest = 0; long reads = 0;
bool VoiceStreamManager::readInstrumentFramesBlocking(int, int, uint32_t from, uint32_t n, int16_t* d)
{ if (broken) return false; if (n > widest) widest = n; reads++; for (uint32_t i = 0; i < n; i++) d[i] = from + i < card.size() ? card[from + i] : 0; return true; }
VoiceStreamManager voiceStreamManager;
struct Result { uint16_t s[64] = {}; uint8_t n = 0; long most = 0, steps = 0; };
static Result go(bool streamed, bool old = false)
{ Result r; if (old) { r.n = 3; r.s[1] = 1000; r.s[2] = 2000; } V x = card; strInstrument in; memcpy(in.slices, r.s, sizeof r.s); in.sliceNumber = r.n; mtSliceDetector d; d.start(streamed ? nullptr : x.data(), card.size(), &in, streamed ? 3 : -1); // no room after x: the address checker sees every read past the end
  while (d.getState() && r.steps < 100000) { const long before = reads; d.update(); r.most = std::max(r.most, reads - before); r.steps++; } memcpy(r.s, in.slices, sizeof r.s); r.n = in.sliceNumber; return r; }
static Slices positions(const Result& r) { Slices s; s.count = r.n; for (int i = 0; i < r.n; i++) s.position[i] = fromInstrument(r.s[i], card.size()); return s; }
int main()
{
  srand(5); int differ = 0, slices = 0; long most = 0;
  for (int t = 0; t < 300; t++) { card.assign(t < 40 ? 1 + rand() % 3000 : 12000 + rand() % 400000, 0); int gap = 3000 + rand() % 40000; for (size_t i = 0; i < card.size(); i++) card[i] = (int16_t)((rand() % 24000 - 12000) * exp(-(double)(i % gap) / (500 + t * 20)));
    Result a = go(false), b = go(true); slices += a.n; most = std::max(most, b.most); if (a.n != b.n || a.n == 0 || memcmp(a.s, b.s, sizeof a.s)) differ++; }
  printf("      300 samples, %d slices; at most %ld reads in one update, %u samples wide\n", slices, most, widest);
  CHECK("streamed: the same slices as in memory", differ == 0); CHECK("streamed: inside the buffer, at most 4 reads at a time", widest * 2 <= sizeof externalRamFileManagerBuffL && most <= 4);
  broken = true; Result e = go(true, true); CHECK("card error: stops at once, the old slices stay", e.steps == 1 && e.n == 3 && e.s[1] == 1000 && e.s[2] == 2000); broken = false;
  struct { const char *name, *p; double bpm; int bars; double swing, jit, room; int atLeast; } set[] = {
    { "1 bar at 172 with ghost notes", "K.K.SgHgKgKKSgHg", 172, 1, .05, 4, .002, 80 }, { "1 bar at 172, rolling", "K.HgS.HgHgK.SgHg", 172, 1, .05, 4, .003, 85 },
    { "two-step 174", "K.H.S.HK.HK.S.H.", 174, 2, 0, 0, .0005, 100 }, { "funk 136, swung", "K.K.S.HgHgKKHSH.", 136, 2, .08, 4, .002, 95 }, { "slow 102, noisy", "K.HHSHHKHKHHSHHg", 102, 1, .1, 5, .004, 100 } };
  for (auto& t : set) for (int squash = 0; squash < 2; squash++)
  { int all = 0, found = 0, missed = 0, extra = 0; double worst = 0;
    for (int seed = 1; seed <= 20; seed++) { Break b = make(t.p, t.bpm, t.bars, t.swing, t.jit, t.room, seed); if (squash) { double e = 0; for (auto& v : b.x) { const double a = fabs((double)v); e = a > e ? a : e * .9998; v = (int16_t)std::clamp(v * pow(std::max(e, 300.) / 16000, -.5), -32000., 32000.); } }
      card = b.x; const Score s = score(positions(go(false)), b, "KS"); all += b.hits.size(); found += s.found; missed += s.missed; extra += s.extra; worst = std::max(worst, s.worstMs); }
    printf("      %s%s: %d %% of %d hits, %d kick or snare missed, %d invented, worst %.1f ms\n", t.name, squash ? ", squashed" : "", found * 100 / all, all, missed, extra, worst);
    CHECK("fast breaks: every kick and snare, nothing invented", missed == 0 && extra <= 1 && found * 100 / all >= t.atLeast && worst < 8); }
  { card.assign(88200, 0); Result r = go(false); CHECK("silence: one slice", r.n == 1 && r.s[0] == 0);
    for (int k = 0; k < 6; k++) for (int i = 0; i < 4000; i++) card[9000 + k * 12000 + i] = (int16_t)((rand() % 24000 - 12000) * exp(-i / 700.)); r = go(false); const Slices s = positions(r);
    CHECK("silence in front: the first slice is the first hit", r.n == 6 && abs((int)s.position[0] - 9000) < 200);
    for (int i = 0; i < 88200; i++) card[i] = (int16_t)(12000 * sin(6.2832 * 55 * i / 44100) * std::min(1., i / 300.)); r = go(false); CHECK("a held bass note: one slice", r.n == 1);
    card.assign(44100 * 20, 0); for (int k = 0; k < 160; k++) for (int i = 0; i < 3000; i++) card[k * 5500 + i] = (int16_t)((rand() % 24000 - 12000) * exp(-i / 700.)); r = go(false); CHECK("160 hits: 64 slices, in order", r.n == 64 && std::is_sorted(r.s, r.s + 64)); }
  printf("auto slice: %d failed\n", failed); return failed != 0; }
'''
STUBS = {"mtStructs.h": "#pragma once\n#include <cstdint>\nconstexpr int MAX_SLICE_NUMBER = 64, MAX_16BIT = 65535; struct strInstrument { uint16_t slices[64] = {}; uint8_t sliceNumber = 0; }; inline uint16_t& sliceAt(strInstrument& i, int k) { return i.slices[k]; }\n",
         "VoiceStreamManager.h": "#pragma once\n#include <cstdint>\nstruct VoiceStreamManager { bool readInstrumentFramesBlocking(int, int, uint32_t, uint32_t, int16_t*); };\nextern VoiceStreamManager voiceStreamManager;\n",
         "fileTransfer.h": "#define READ_WRITE_BUFOR_SIZE 32640\n", "MoreSlices.h": "namespace MoreSlices { inline void warn(int, int) {} }\n", "cr_section_macros.h": "#define __NOINIT(x)\n"}
with tempfile.TemporaryDirectory() as d:
    for name, text in STUBS.items(): open(os.path.join(d, name), "w").write(text)
    for name in ("mtSliceDetector.cpp", "mtSliceDetector.h"): open(os.path.join(d, name), "w").write(open(os.path.join(ROOT, "core/source", name), encoding="utf-8").read())
    open(d + "/t.cpp", "w").write(MAIN)
    subprocess.check_call(["g++", "-std=c++20", "-O1", "-w", "-fsanitize=address", "-I" + d, "-I" + ROOT + "/core/effector", "-I" + ROOT + "/tools/fx", d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
