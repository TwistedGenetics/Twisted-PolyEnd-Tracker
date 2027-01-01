#!/usr/bin/env python3
"""Twisted (TG-103, 107, 108): preset steps, Mutate's arithmetic, and Synth::compare() itself on a card that can fail."""
import os, re, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
source = open(os.path.join(ROOT, "core/synth/Synth.cpp"), encoding="utf-8").read().replace("\r\n", "\n")
header = open(os.path.join(ROOT, "core/synth/Synth.h"), encoding="utf-8").read().replace("\r\n", "\n")
code = source[source.index("bool Synth::isComparing(int part)"):source.index("void Synth::saveDirtyWorkspacePatches()")].replace("fmt::format(\"{}{}\", ", "two(")
code = code.replace("fmt::format", "two")
enum = re.search(r"    enum class Compare[^\n]*\n", header).group(0)
state = header[header.index("        struct Other\n"):header.index("    std::array<Part, kSynthParts> parts;")].rsplit("    };", 1)[0]
TEST = r"""
#include "PresetStep.h"
#include "PresetMorph.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <string>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
constexpr int kSynthMacrosCount = 6;
static std::string two(char c, int part) { return std::string(1, c) + std::to_string(part); }
#define DISABLE_AUDIO_INTERRUPTS()
#define ENABLE_AUDIO_INTERRUPTS()
namespace polysynth { enum class InstrumentTypeId { kCraftySynth = 77 }; struct Patch { int type = 0, sound = 0; std::optional<float> v[5]; int writes = 0; using optional_paramvalue_t = std::optional<float>; void startBatchUpdate() { batches++; } void finishBatchUpdate() {} int batches = 0; enum class ParamChangeSource { kKnob }; struct Param { bool isEnum; float minValue, maxValue; }; struct Meta { std::vector<Param> params{ { true, 0, 9 }, { false, 0, 1 }, { false, -3, 3 }, { false, -60, 12 }, { false, 0, 1 } }; }; const Meta& getMetadata() const { static Meta m; return m; }
    std::optional<float> getParamValue(size_t i) const { return v[i]; } void setParamValue(size_t i, std::optional<float> x, ParamChangeSource) { v[i] = x; writes++; } }; }
// model 1: value 3 counts from the preset, as in CRAFTY, REESE, SUB, SUB2 and JUNO
namespace twisted_offsets { struct Base { int value = 0, low = 0, high = 0; int with(float k) const { return std::clamp(value + (int)std::lround(k), low, high); } };
static bool baseOf(polysynth::InstrumentTypeId t, int preset, int param, Base& to) { if (t != polysynth::InstrumentTypeId(1) || param != 3) return false; to = { preset * 12 % 100, 0, 127 }; return true; } }
namespace crafty_library { static void morph(polysynth::Patch&, const float*, const float*, float) { abort(); } } // its own test: tools/crafty_library/part_test.cpp
struct SynthPartSettings { uint8_t macroValue[6]; };
struct Store { std::map<std::string, polysynth::Patch> files; bool full = false, broken = false; int writes = 0;
    bool savePatch(const std::string& n, const polysynth::Patch& p) { if (full) return false; writes++; files[n] = p; return true; }
    bool loadPatch(const std::string& n, polysynth::Patch& p, bool) { if (!files.count(n) || broken) return false; p = files[n]; return true; }
    std::optional<polysynth::InstrumentTypeId> loadPatchInstrumentType(const std::string& n) { if (!files.count(n)) return {}; return polysynth::InstrumentTypeId(files[n].type); } };
struct Synth { ENUM
    Compare compare(int part, SynthPartSettings& settings, bool keep); bool isComparing(int part); bool morph(int part, SynthPartSettings& settings, int by);
    struct Part { polysynth::InstrumentTypeId instrumentTypeId = {}; std::shared_ptr<polysynth::Patch> patch = std::make_shared<polysynth::Patch>(); std::string patchName; bool patchDirty = false;
STATE }; std::array<Part, 3> parts; std::shared_ptr<Store> patchStoreWorkspace = std::make_shared<Store>(); };
CODE
static uint32_t seed = 1; static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % unsigned(n)); } static float one() { return float(rnd(1 << 20)) / float(1 << 20); }
int main()
{
    using C = Synth::Compare;
    { Synth s; SynthPartSettings m = { { 1, 2, 3, 4, 5, 6 } }; auto& p = s.parts[1]; p.patch->sound = 10; p.patchName = "Ten"; CHECK(!s.isComparing(1) && s.compare(1, m, false) == C::kKept && s.isComparing(1) && p.patch->sound == 10);
      p.patch->sound = 11; m.macroValue[0] = 99; p.patchName = "Eleven"; CHECK(s.compare(1, m, false) == C::kNowA && p.patch->sound == 10 && p.patchName == "Ten" && m.macroValue[0] == 1 && p.patchDirty);
      CHECK(s.compare(1, m, false) == C::kNowB && p.patch->sound == 11 && p.patchName == "Eleven" && m.macroValue[0] == 99); p.patch->sound = 12; CHECK(s.compare(1, m, true) == C::kKept); p.patch->sound = 13; CHECK(s.compare(1, m, false) == C::kNowA && p.patch->sound == 12);
      for (auto& [n, f] : s.patchStoreWorkspace->files) CHECK(n == "A1" || n == "B1"); } // never "1", the part's own patch
    for (int i = 0; i < 5000; i++) // morphing: the ends are the two sounds exactly, between them each value goes one way, and A / B has both as they were
    {
        Synth s; SynthPartSettings m = {}; auto& p = s.parts[2]; auto& card = *s.patchStoreWorkspace; const auto make = [&] { for (int k = 0; k < 5; k++) { const auto& q = p.patch->getMetadata().params[k]; const float x = q.minValue + (q.maxValue - q.minValue) * one(); p.patch->v[k] = k == 0 || k == 2 ? std::round(x) : x; } if (!rnd(3)) p.patch->v[4].reset(); for (auto& x : m.macroValue) x = uint8_t(rnd(128)); };
        CHECK(!s.morph(2, m, 10)); make(); const auto a = *p.patch; const auto ma = m; CHECK(s.compare(2, m, false) == C::kKept); make(); const auto b = *p.patch; const auto mb = m; const auto same = [&](const polysynth::Patch& x, const SynthPartSettings& y) { for (int k = 0; k < 5; k++) if (p.patch->v[k] != x.v[k]) return false; return !memcmp(m.macroValue, y.macroValue, 6); };
        const bool fromA = rnd(2); if (fromA) { CHECK(s.compare(2, m, false) == C::kNowA && same(a, ma)); } card.full = !rnd(10); if (card.full) { CHECK(!s.morph(2, m, 5) && p.morphed < 0 && same(fromA ? a : b, fromA ? ma : mb)); card.full = false; }
        CHECK(s.morph(2, m, 0) && p.morphed == (fromA ? 0 : 100) && same(fromA ? a : b, fromA ? ma : mb)); CHECK(s.morph(2, m, -100) && same(a, ma)); float last[5]; for (int k = 0; k < 5; k++) last[k] = a.v[k].value_or(0);
        for (int t = 1; t <= 100; t++) { p.patch->writes = 0; CHECK(s.morph(2, m, 1) && p.morphed == t && p.patch->writes <= 5); for (int k = 0; k < 5; k++) { if (!a.v[k] || !b.v[k]) { CHECK(p.patch->v[k] == (t < 50 ? a.v[k] : b.v[k])); continue; } const float x = *p.patch->v[k], lo = std::min(*a.v[k], *b.v[k]), hi = std::max(*a.v[k], *b.v[k]); CHECK(x >= lo && x <= hi && (*b.v[k] >= *a.v[k] ? x >= last[k] - 1e-5f : x <= last[k] + 1e-5f)); if (k == 0) CHECK(x == *a.v[k] || x == *b.v[k]); if (k == 2) CHECK(x == std::round(x)); last[k] = x; } }
        CHECK(same(b, mb)); CHECK(s.morph(2, m, -rnd(60))); const int way = rnd(3); if (way == 0) { const auto here = *p.patch; CHECK(s.compare(2, m, true) == C::kKept && p.morphed < 0); CHECK(s.compare(2, m, false) == C::kNowA); for (int k = 0; k < 5; k++) CHECK(p.patch->v[k] == here.v[k]); }
        else { const C c = s.compare(2, m, false); CHECK(c == (fromA ? C::kNowB : C::kNowA) && same(fromA ? b : a, fromA ? mb : ma)); CHECK(s.compare(2, m, false) == (fromA ? C::kNowA : C::kNowB) && same(fromA ? a : b, fromA ? ma : mb)); }
    }
    for (int i = 0; i < 3000; i++) // between two presets: what is heard goes evenly from one to the other, across the change of preset
    {
        Synth s; SynthPartSettings m = {}; auto& p = s.parts[1]; p.instrumentTypeId = polysynth::InstrumentTypeId(1); p.patch->type = 1; const auto make = [&] { p.patch->v[0] = float(rnd(10)); p.patch->v[1] = one(); p.patch->v[2] = 1; p.patch->v[3] = float(rnd(73) - 60); p.patch->v[4] = one(); };
        const auto heard = [&](const polysynth::Patch& x) { twisted_offsets::Base b; CHECK(twisted_offsets::baseOf(p.instrumentTypeId, int(*x.v[0]), 3, b)); return b.with(*x.v[3]); };
        make(); const auto a = *p.patch; CHECK(s.compare(1, m, false) == C::kKept); make(); const auto b = *p.patch; CHECK(s.morph(1, m, -100)); const int from = heard(a), to = heard(b); CHECK(heard(*p.patch) == from && p.patch->v[3] == a.v[3]);
        for (int t = 1; t <= 100; t++) { p.patch->batches = 0; CHECK(s.morph(1, m, 1)); CHECK(*p.patch->v[0] == *(t < 50 ? a : b).v[0]); if (*a.v[0] != *b.v[0]) CHECK(std::abs(heard(*p.patch) - (from + (to - from) * t / 100.0)) <= 0.51); CHECK(p.patch->batches == (*a.v[0] != *b.v[0])); }
        for (int k = 0; k < 5; k++) CHECK(p.patch->v[k] == b.v[k]);
    }
    for (int i = 0; i < 20000; i++) // against a plain pair of sounds, on a card that fails now and then
    {
        Synth s; SynthPartSettings m = {}; int pair[2] = {}, heard = -1; auto& p = s.parts[0]; auto& card = *s.patchStoreWorkspace;
        for (int k = 0; k < 20; k++)
        {
            const int was = p.patch->sound; card.full = !rnd(6); card.broken = !rnd(8);
            switch (rnd(6))
            {
                case 0: case 1: p.patch->sound = rnd(1000); break;
                case 2: if (!rnd(4)) { card.files.clear(); } break; // another project
                case 3: if (!rnd(4)) { p.instrumentTypeId = polysynth::InstrumentTypeId(p.patch->type = rnd(3)); p.heard = -1; heard = -1; } break; // another model
                default:
                {
                    const bool keep = !rnd(4), goes = s.isComparing(0) && !keep; CHECK(!goes || heard >= 0); const C c = s.compare(0, m, keep);
                    if (!goes) { CHECK(c == (card.full ? C::kNotSaved : C::kKept) && p.patch->sound == was); heard = card.full ? -1 : 1; pair[0] = was; }
                    else if (card.full) CHECK(c == C::kNotSaved && p.patch->sound == was);
                    else if (card.broken) { CHECK(c == C::kLost && p.patch->sound == was); heard = -1; }
                    else { pair[heard] = was; heard ^= 1; CHECK(c == (heard ? C::kNowB : C::kNowA) && p.patch->sound == pair[heard] && p.patch->type == int(p.instrumentTypeId)); }
                }
            }
        }
    }
    for (int i = 0; i < 20000; i++) { const int n = rnd(40); std::vector<char> ok(n + 1); for (auto& x : ok) x = char(rnd(3) == 0); const int at = rnd(n + 2) - 1, way = rnd(2) ? 1 : -1, to = twisted_preset::step(at, way, n, [&](int k) { CHECK(k >= 0 && k < n); return ok[k] != 0; }); int want = at; for (int k = at + way; k >= 0 && k < n; k += way) if (ok[k]) { want = k; break; } CHECK(to == want); }
    { long moved = 0, ends = 0; float most = 0; for (int i = 0; i < 200000; i++) { const float v = rnd(10) ? one() : float(rnd(2)), to = twisted_preset::knob(v, one(), one()); CHECK(to >= 0 && to <= 1); moved += to != v; most = std::max(most, std::fabs(to - v)); if (v == 0 || v == 1) ends += to != v; } CHECK(moved > 76000 && moved < 84000 && most <= 0.1251f && ends > 7000); }
    { int changed = 0, seen[7] = {}; for (int i = 0; i < 100000; i++) { const int v = rnd(7), to = twisted_preset::choice(v, 6, one(), one()); CHECK(to >= 0 && to < 7); changed += to != v; seen[to]++; } CHECK(changed > 6000 && changed < 8500); for (int k : seen) CHECK(k > 13000 && k < 15600); CHECK(twisted_preset::choice(0, 0, 0, 1) == 0 && twisted_preset::choice(1, 3, 0, 1) == 3); }
    puts("preset tools: all passed");
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/t.cpp", "w").write(TEST.replace("ENUM", enum).replace("STATE", state).replace("CODE", code).replace("#include <string>", "#include <string>\n#include <vector>", 1))
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-fsanitize=address,undefined", "-I" + os.path.join(ROOT, "core/include"), "-I" + os.path.join(ROOT, "core/synth"), "-include", "cstring", "-include", "cmath", d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
