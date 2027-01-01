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
namespace polysynth { struct Patch { int type = 0, sound = 0; }; }
struct SynthPartSettings { uint8_t macroValue[6]; };
struct Store { std::map<std::string, polysynth::Patch> files; bool full = false, broken = false; int writes = 0;
    bool savePatch(const std::string& n, const polysynth::Patch& p) { if (full) return false; writes++; files[n] = p; return true; }
    bool loadPatch(const std::string& n, polysynth::Patch& p, bool) { if (!files.count(n) || broken) return false; p = files[n]; return true; }
    std::optional<int> loadPatchInstrumentType(const std::string& n) { if (!files.count(n)) return {}; return files[n].type; } };
struct Synth { ENUM
    Compare compare(int part, SynthPartSettings& settings, bool keep); bool isComparing(int part);
    struct Part { int instrumentTypeId = 0; std::shared_ptr<polysynth::Patch> patch = std::make_shared<polysynth::Patch>(); std::string patchName; bool patchDirty = false;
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
                case 3: if (!rnd(4)) { p.instrumentTypeId = p.patch->type = rnd(3); p.heard = -1; heard = -1; } break; // another model
                default:
                {
                    const bool keep = !rnd(4), goes = s.isComparing(0) && !keep; CHECK(!goes || heard >= 0); const C c = s.compare(0, m, keep);
                    if (!goes) { CHECK(c == (card.full ? C::kNotSaved : C::kKept) && p.patch->sound == was); heard = card.full ? -1 : 1; pair[0] = was; }
                    else if (card.full) CHECK(c == C::kNotSaved && p.patch->sound == was);
                    else if (card.broken) { CHECK(c == C::kLost && p.patch->sound == was); heard = -1; }
                    else { pair[heard] = was; heard ^= 1; CHECK(c == (heard ? C::kNowB : C::kNowA) && p.patch->sound == pair[heard] && p.patch->type == p.instrumentTypeId); }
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
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-fsanitize=address,undefined", "-I" + os.path.join(ROOT, "core/include"), d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
