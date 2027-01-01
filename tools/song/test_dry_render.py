#!/usr/bin/env python3
"""Twisted (TG-119, 135): mtAudioExport::handleDry() itself: the sum of the parts, from the first step on, with its tail, in the file."""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
s = open(ROOT + "/core/Exporter/mtAudioExport.cpp", encoding="utf-8").read().replace("\r\n", "\n"); h = open(ROOT + "/core/Exporter/mtAudioExport.h", encoding="utf-8").read().replace("\r\n", "\n")
code = s[s.index("__attribute__((noinline)) bool mtAudioExport::sumDry"):s.index("void mtAudioExport::callBackExternalSettings()\n{")]; dry = h[h.index("    struct Dry\n"):h.index("    void setDry(")]
TEST = r"""
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
#define AUDIO_BLOCK_SAMPLES 128
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
struct AudioRecordQueue { std::vector<int16_t> b; int held = 0; bool available() { return !b.empty(); } int16_t* readBuffer() { held++; return b.data(); } void freeBuffer() { held--; b.clear(); } };
struct mtAudioExport { enum enStem { stem_reverb = 11, stem_delay, stem_master, stem_totalCount };
DRY
    Dry dry; float dryPeak = 0; bool dryBegun = false, lastSequenceStep = false; int buffersAfterStop = 0, consecutiveEmptyBuffers = 0; uint16_t bufferedBlocks[14] = {}, maxBlocksForStem = 70; static constexpr float kAudioSampleRate = 44100.0f; std::vector<int16_t> file; int ended = 0;
    bool sumDry(int16_t* to); void handleDry(); void saveMasterBufferToSD(uint8_t); void finishRender() { saveMasterBufferToSD(1); ended++; } };
struct ExportQueues { enum ExportChannels { kLeft, kRight, kChannelsCount }; AudioRecordQueue q[2][14]; AudioRecordQueue* getQueue(ExportChannels c, mtAudioExport::enStem s) { return &q[c][s]; } };
struct { ExportQueues x; ExportQueues* getExportQueues() { return &x; } } engine;
static int16_t renderBuffer[2 * 128 * 70];
void mtAudioExport::saveMasterBufferToSD(uint8_t) { file.insert(file.end(), renderBuffer, renderBuffer + 256 * bufferedBlocks[stem_master]); }
CODE
int main()
{
    std::mt19937 r(5); const auto any = [&](int n) { return int(r() % n); }; long n = 0;
    for (int run = 0; run < 300; run++)
    {
        mtAudioExport e; e.dry.gain = (1 + any(40)) / 20.0f; e.dry.tail = any(2); const int before = any(4), body = 1 + any(300), ring = any(200); const int loud = any(3) ? 2500 : 32767; const unsigned parts = any(2048); std::vector<float> want; float peak = 0; int k = 0;
        for (; !e.ended && k < 6000; k++)
        {
            e.dryBegun = k >= before; e.lastSequenceStep |= k >= before + body; const bool sounds = k < before + body + ring; float sum[2][128] = {};
            for (int s = 0; s < 11; s++) for (int c = 0; c < 2; c++) if (parts >> s & 1 && sounds && any(20)) { std::vector<int16_t> b(128); for (int i = 0; i < 128; i++) { b[i] = int16_t(any(2 * loud + 1) - loud); sum[c][i] += b[i]; } engine.x.q[c][s].b = b; }
            e.handleDry(); for (auto& c : engine.x.q) for (auto& q : c) CHECK(q.b.empty() && q.held == 0);
            if (k >= before) for (int i = 0; i < 128; i++) for (int c = 0; c < 2; c++) { const float x = sum[c][i] * e.dry.gain; peak = std::max(peak, std::fabs(x)); want.push_back(std::clamp(x, -32767.0f, 32767.0f)); }
        }
        CHECK(e.ended == 1 && e.file.size() == want.size() && std::fabs(e.dryPeak - peak) < 1); for (size_t i = 0; i < want.size(); i++) CHECK(std::fabs(e.file[i] - want[i]) <= 0.501f); // starts with the first step, nothing missing between the writes
        const int length = k - before, heard = parts ? body + ring : 0; if (!e.dry.tail) CHECK(length == body + 1); else CHECK(length > std::max(heard, body) && length < std::max(heard, body) + 50); n += length;
    }
    { mtAudioExport e; e.dry = { 1, true }; e.dryBegun = e.lastSequenceStep = true; int k = 0; for (; !e.ended; k++) { engine.x.q[0][8].b.assign(128, int16_t(9000)); e.handleDry(); CHECK(k < 4000); } CHECK(k > 3000); } // a sound without an end: ten seconds
    printf("dry render: %ld blocks passed\n", n);
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/t.cpp", "w").write(TEST.replace("DRY", dry).replace("CODE", code)); subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", d + "/t.cpp", "-o", d + "/t"]); sys.exit(subprocess.call([d + "/t"]))
