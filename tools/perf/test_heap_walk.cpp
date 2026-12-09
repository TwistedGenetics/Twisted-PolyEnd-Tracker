// Twisted (TWP-067): host test of the checked heap walk (core/include/TwistedHeap.h).
// A fake 32-bit memory stands in for the heap; reads outside it fail the test, because
// the whole point of the walk is that it never reads through a link it has not checked.
#include "TwistedHeap.h"
#include <cstdio>
#include <cstring>
#include <map>

static const uint32_t LO = 0x20030000u, HI = 0x20051E00u;
static std::map<uint32_t, uint32_t> mem;
static int wildReads = 0, checks = 0, failed = 0;

static uint32_t rd(uint32_t a)
{
    if (a < LO || a > HI - 4u || (a & 3u))
    {
        wildReads++;
        return 0xDEADBEEFu;
    }
    auto it = mem.find(a);
    return it == mem.end() ? 0xA5A5A5A5u : it->second;
}
static void chunk(uint32_t at, uint32_t size, uint32_t next)
{
    mem[at] = size;
    mem[at + 4] = next;
}
static void expect(const char* what, bool got, bool want, uint32_t bad = 0, uint32_t wantBad = 0)
{
    checks++;
    const bool ok = got == want && (want || bad == wantBad) && wildReads == 0;
    if (!ok)
    {
        failed++;
        printf("FAIL %s: got %d want %d, bad %08x want %08x, wild reads %d\n", what, got, want, bad, wantBad,
               wildReads);
    }
    wildReads = 0;
}

static uint32_t freeB = 0, n = 0, bad = 0;
static void expectBad(const char* what, uint32_t head, uint32_t wantBad)
{
    bad = 0;
    const bool got = twHeapWalk(head, LO, HI, rd, &freeB, &n, &bad);
    expect(what, got, false, bad, wantBad);
}

int main()
{

    // empty list
    expect("empty", twHeapWalk(0u, LO, HI, rd, &freeB, &n, &bad), true);
    checks++; if (freeB != 0 || n != 0) { failed++; printf("FAIL empty totals\n"); }

    // three good chunks, the last one ending exactly at the heap limit
    mem.clear();
    chunk(LO, 16, LO + 0x100);
    chunk(LO + 0x100, 0x200, HI - 64);
    chunk(HI - 64, 64, 0);
    expect("good", twHeapWalk(LO, LO, HI, rd, &freeB, &n, &bad), true);
    checks++; if (freeB != 16 + 0x200 + 64 || n != 3) { failed++; printf("FAIL good totals %u %u\n", freeB, n); }

    // the Build B case: a link pointing at an address that is not memory at all
    chunk(LO + 0x100, 0x200, 0x0e2b01d0u);
    expectBad("wild link", LO, 0x0e2b01d0u);
    // a link into the stack, above the heap
    chunk(LO + 0x100, 0x200, HI + 0x100);
    expectBad("link above heap", LO, HI + 0x100);
    // a link whose header would straddle the limit
    chunk(LO + 0x100, 0x200, HI - 4);
    expectBad("link at the edge", LO, HI - 4);
    // not word aligned
    chunk(LO + 0x100, 0x200, LO + 0x402);
    expectBad("misaligned link", LO, LO + 0x402);
    // a link going backwards (a loop)
    chunk(LO + 0x100, 0x200, LO);
    expectBad("loop", LO, LO);
    // a link to itself
    chunk(LO + 0x100, 0x200, LO + 0x100);
    expectBad("self link", LO, LO + 0x100);
    // the next chunk starting inside this one
    chunk(LO + 0x100, 0x200, LO + 0x180);
    chunk(LO + 0x180, 16, 0);
    expectBad("overlap", LO, LO + 0x180);
    // sizes: text written over a free chunk (the Build B figure), zero, odd, past the limit
    const uint32_t sizes[] = { 1718651077u, 0u, 4u, 18u, 0x80000000u, 0xFFFFFFFCu, HI - (LO + 0x100) + 4u };
    for (uint32_t s : sizes)
    {
        chunk(LO + 0x100, s, 0);
        expectBad("bad size", LO, LO + 0x100);
    }
    // the largest size that still fits is fine
    chunk(LO + 0x100, HI - (LO + 0x100), 0);
    expect("size to the limit", twHeapWalk(LO, LO, HI, rd, &freeB, &n, &bad), true);
    // a bad head
    expectBad("head below heap", LO - 8, LO - 8);
    expectBad("head wild", 0x43202f05u, 0x43202f05u);

    // every 32-bit pattern family as a link from a good chunk: never a wild read
    mem.clear();
    uint32_t x = 12345;
    for (int i = 0; i < 2000000; i++)
    {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        uint32_t link = (i & 1) ? x : (LO + (x % (HI - LO + 64)) - 32);
        chunk(LO, 16, link);
        twHeapWalk(LO, LO, HI, rd, &freeB, &n, &bad);
        if (wildReads) { failed++; printf("FAIL wild read through link %08x\n", link); break; }
    }
    checks++;
#ifdef TW_SELFTEST_BREAK
    failed++;
    printf("FAIL deliberate (TW_SELFTEST_BREAK)\n");
#endif
    printf("heap walk: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
