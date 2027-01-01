// Twisted (CE-009): plugin memory and file checks on a computer. test_psyn_memory [.psyn file ...]
#include "PluginMemory.h"
#include "PsynImage.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/mman.h>
#include <vector>
using namespace twpsyn;
static int failed = 0;
static void check(bool ok, const std::string& what) { failed += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); }
static uint32_t rng = 7; static uint32_t rnd(uint32_t n) { rng = rng * 1103515245u + 12345u; return (rng >> 8) % n; }
struct File { std::vector<uint8_t> b; size_t at = 0; long failAt = -1; };
static int32_t rd(void* c, void* to, uint32_t n)
{
    auto& f = *(File*)c;
    if (f.failAt >= 0 && f.failAt-- == 0) return -1;
    n = std::min<size_t>(n, f.b.size() - f.at); memcpy(to, f.b.data() + f.at, n); f.at += n; return n;
}
int main(int argc, char** argv)
{
    constexpr uint32_t whole = (60 * 1024 - 64 - 1024 - 320 - 64) * 1024;
    {
        PluginMemory m(whole);
        check(m.limit() == whole && m.taken() == 0, "no plugin: the samples have every byte");
        check(m.take(175000, whole) == -1 && m.limit() == whole, "full sample memory: refused, nothing taken");
        check(m.take(175000, whole - 174000) == -1 && m.limit() == whole, "a little too full: refused, nothing taken");
        const int a = m.take(175000, whole - 200000);
        check(a >= 0 && m.taken() <= 192 * 1024 && (m.from(a) + 0u) % 16384 == 0 && m.limit() >= whole - 200000, "room for it: taken from the end");
        m.giveBack(a);
        check(m.limit() == whole, "plugin gone: every byte is back");
        const int x = m.take(100000, 0), y = m.take(150000, 0), z = m.take(90000, 0);
        check(x >= 0 && y >= 0 && z >= 0 && m.take(1000, 0) == -1, "three parts, no fourth");
        const uint32_t low = m.limit(); m.giveBack(y);
        check(m.limit() == low, "the middle one gone: the others stay where they are");
        check(m.take(120000, low) >= 0 && m.limit() == low, "a gap is used again without taking more, even with the samples full");
    }
    bool ok = true;
    for (int run = 0; run < 2000; run++)
    {
        PluginMemory m(whole); uint32_t samples = 0; int have[3] = {}; 
        for (int i = 0; i < 200; i++)
        {
            const uint32_t before = m.limit();
            if (rnd(3) == 0) { const uint32_t want = rnd(whole); if (want <= m.limit()) samples = want; }
            else if (rnd(2))
            {
                const uint32_t n = 1 + rnd(rnd(2) ? 300000 : 9000000); const int p = m.take(n, samples);
                if (p < 0) ok &= m.limit() == before;
                else { ok &= !have[p] && m.bytes(p) >= n && m.from(p) % 16384 == 0; have[p] = 1; }
            }
            else { const int p = rnd(3); m.giveBack(p); have[p] = 0; }
            ok &= m.limit() >= samples && m.limit() <= whole;
            for (int p = 0; p < 3; p++) for (int q = 0; q < p; q++)
                if (have[p] && have[q]) ok &= m.from(p) + m.bytes(p) <= m.from(q) || m.from(q) + m.bytes(q) <= m.from(p);
            for (int p = 0; p < 3; p++) if (have[p]) ok &= m.from(p) + m.bytes(p) <= whole && m.from(p) >= samples;
            if (!have[0] && !have[1] && !have[2]) ok &= m.limit() == whole;
        }
    }
    check(ok, "400,000 random steps: a piece never touches a sample or another piece");

    std::vector<uint8_t> room(300000 + 64, 0xA5); Arena a; ok = true;
    a.init(room.data() + 5, 300000);
    std::vector<std::pair<uint8_t*, uint32_t>> held;
    for (int i = 0; i < 200000; i++)
    {
        if (held.size() < 40 && rnd(2)) { const uint32_t n = 1 + rnd(12000); auto* p = (uint8_t*)a.alloc(n); if (p) { for (uint32_t k = 0; k < n; k += 7) ok &= p[k] == 0; memset(p, held.size() + 1, n); ok &= (uintptr_t)p % 32 == 0; held.push_back({ p, n }); } }
        else if (!held.empty()) { const size_t k = rnd(held.size()); const uint8_t v = held[k].first[0]; for (uint32_t q = 0; q < held[k].second; q += 11) ok &= held[k].first[q] == v; a.free(held[k].first); a.free(held[k].first); held.erase(held.begin() + k); }
        a.free(room.data() + rnd(room.size()) / 8 * 8 + 4); // not a block
    }
    for (auto& h : held) a.free(h.first);
    for (int i = 0; i < 5; i++) ok &= room[i] == 0xA5;
    for (size_t i = 300005; i < room.size(); i++) ok &= room[i] == 0xA5;
    check(ok && a.used() == 0 && a.largestFree() == a.size() - kBlockHeader && a.alloc(400000) == nullptr, "the plugin's own memory: 200,000 steps, no overlap, nothing outside, all back");

    // the image must lie below 4 GB, as on the Tracker, for its 32-bit addresses
    auto* low = (uint8_t*)mmap((void*)0x20000000, 4 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    PsynHostApi host{};
    for (int i = 1; i < argc; i++)
    {
        std::ifstream in(argv[i], std::ios::binary); File good; good.b.assign(std::istreambuf_iterator<char>(in), {});
        const std::string name = strrchr(argv[i], '/') ? strrchr(argv[i], '/') + 1 : argv[i];
        auto tryIt = [&](File f, uint32_t bytes, bool* clean = nullptr)
        {
            Arena r; r.init(low, bytes); PsynHeader h; Plugin p; const Source s{ rd, &f, (uint32_t)f.b.size() };
            Result res = readHeader(s, h);
            if (res == Result::kOk) res = load(s, h, r, host, p);
            if (clean) *clean = res == Result::kOk ? p.image != nullptr : r.used() == 0 && p.image == nullptr && p.api == nullptr;
            if (res == Result::kOk) unload(p, r);
            return res;
        };
        bool all = tryIt(good, 1 << 20) == Result::kOk, clean = true;
        PsynHeader h; memcpy(&h, good.b.data(), sizeof(h));
        all &= tryIt(good, imageBytes(h), &clean) == Result::kNoMemory && clean;
        for (long k = 0; k < 40; k++) { File f = good; f.failAt = k; const Result r = tryIt(f, 1 << 20, &clean); all &= clean && (r == Result::kOk || r == Result::kReadError); }
        for (int k = 0; k < 300; k++) { File f = good; f.b.resize(rnd(good.b.size())); all &= tryIt(f, 1 << 20, &clean) != Result::kOk && clean; }
        for (int k = 0; k < 3000; k++) { File f = good; for (int q = 0; q < 3; q++) f.b[rnd(2) ? rnd(128) : good.b.size() - 1 - rnd(h.reloc_count * 4)] = rnd(256); tryIt(f, 1 << 20, &clean); all &= clean; }
        check(all, name + ": loads; too little memory, a failing card, 300 cut and 3,000 damaged files leave nothing behind");
    }
    printf("\nplugin memory: %d failed\n", failed);
    return failed != 0;
}
