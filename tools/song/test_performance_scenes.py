#!/usr/bin/env python3
"""Twisted (TG-099): performanceEngine.cpp itself. After anything that pads, tracks and the wheel can do, a scene sounds as the same pads pressed on a Tracker at rest."""
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PLACE = os.path.join(ROOT, "core/interface/performanceMode/")
STUB = r"""
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
constexpr int kMaxAllTracksInTrackers = 16, kPerformanceTracks = 16;
struct Perf { uint16_t perfTracksPatterns[16]; uint8_t perfFxPlaces[12]; int16_t perfFxValues[12][4]; uint8_t perfSelectedValues[12], perfTracksState[8]; };
inline struct { Perf values; } mtConfig, mtProject;
inline void saveConfig() {} inline void saveConfigAsap() {}
struct Manager { void setProjectStructChanged() {} void autosaveProjectStruct_ASAP() {} }; inline Manager newFileManager;
struct Seq { bool isPerformanceMode() { return false; } void exitPerformanceMode() {} }; inline Seq sequencer;
struct Eng { void performanceModeEndAll() {} }; inline Eng engine;
template <typename... T> int mapClamped(T...) { return 0; }
inline int gTracks = 16; inline int getProjectMaxTracks() { return gTracks; }
"""
TEST = r"""
#include "performanceEngine.cpp"
#include <cstdlib>
#include <random>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
constexpr int kFx = 16; // 1 to 3: filters that block each other, as on the Tracker; 14 and 15: for all tracks at once
cPerformEngine performance(kFx, performanceDataSource, performanceDataSourceCount);
static int heard[kFx][16]; // 0: as if it were not there
template <int N> void setFx(uint8_t track, int16_t v) { if (N <= 3) heard[1][track] = heard[2][track] = heard[3][track] = 0; heard[N][track] = v; }
template <int N> void clearFx(uint8_t track) { if (N <= 3) heard[1][track] = heard[2][track] = heard[3][track] = 0; heard[N][track] = 0; }
static fxSetup setups[kFx];
template <int N> void make() { setups[N] = { -100, 100 }; if (N >= 1 && N <= 3) { setups[N].blockedFx1 = N == 1 ? 2 : 1; setups[N].blockedFx2 = N == 3 ? 2 : 3; } setups[N].isGlobalFx = N >= 14; new cPerformFx(N, "x", setFx<N>, clearFx<N>, &setups[N]); if constexpr (N > 0) make<N - 1>(); }
static std::mt19937 rnd(11); static int any(int n) { return (int)(rnd() % n); }
static void press(int slot, int row) { performance.clearCC(slot); performance.setSelectedRow(slot, row); performance.setSlotState(slot, 1); performance.loadSlotFxValues(slot); performance.loadSlotFxValues(slot); performance.setSlotState(slot, 0); }
static void rest() { performance.turnOff(); performance.resetSelectedRows(); performance.loadSelectedValuesToTempValues(); memset(heard, 0, sizeof(heard)); }
static void play() { for (int n = any(40); n > 0; n--) switch (any(4)) { case 0: performance.toggleTrackState(any(16)); break; case 3: { const int s = any(12); performance.setSelectedRow(s, any(4)); performance.setSlotState(s, 1); performance.loadSlotFxValues(s); performance.changeSlotFxValue(s, any(40) - 20); performance.setSlotState(s, 0); break; } default: press(any(12), any(4)); } }
int main()
{
    make<kFx - 1>(); long on = 0;
    for (int round = 0; round < 20000; round++)
    {
        gTracks = (1 + any(4)) * 4; for (int s = 0; s < 12; s++) { mtConfig.values.perfFxPlaces[s] = any(kFx); for (auto& v : mtConfig.values.perfFxValues[s]) v = any(6) ? any(201) - 100 : 0; }
        rest(); play(); uint8_t row[12]; const uint16_t tracks = performance.getAll(row); CHECK(gTracks == 16 || tracks >> gTracks == 0); // the scene
        int want[kFx][16]; rest(); for (int s = 0; s < 12; s++) if (row[s]) press(s, row[s]); for (int t = 0; t < 16; t++) if (tracks >> t & 1) performance.toggleTrackState(t); memcpy(want, heard, sizeof(want));
        rest(); play(); performance.setAll(row, tracks); uint8_t now[12]; CHECK(performance.getAll(now) == tracks && !memcmp(now, row, sizeof(row)));
        for (int fx = 1; fx < kFx; fx++) { bool here = false; for (auto f : mtConfig.values.perfFxPlaces) here |= f == fx; if (here) for (int t = 0; t < 16; t++) { if (heard[fx][t] != want[fx][t]) { printf("round %d effect %d track %d: %d, not %d\n", round, fx, t, heard[fx][t], want[fx][t]); exit(1); } on += want[fx][t] != 0; } }
        performance.setAll(row, tracks); CHECK(performance.getAll(now) == tracks && !memcmp(now, row, sizeof(row))); // twice: the same
    }
    CHECK(on > 100000); puts("performance scenes: 20,000 passed");
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/stub.h", "w").write(STUB); open(d + "/t.cpp", "w").write(TEST)
    for n in ("mtStructs.h", "fileManager.h", "mtConfig.h", "mtAudioEngine.h", "mtSequencer.h"):
        open(os.path.join(d, n), "w").write('#include "stub.h"\n')
    for n in ("performanceEngine.h", "performanceEngine.cpp", "performanceFx.h"):
        open(os.path.join(d, n), "w").write(open(PLACE + n).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"], env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"}))
