// Twisted (TWP-086): the display's background transfer (SpiBus.cpp, fsl_edma.c: the real sources) with what the processor emulator
// does not have: the data cache. OC RAM is write-back and gets a line only when it is read (board.c, region 7), as on the Tracker.
// The DMA reads memory, never the cache. The display bus counts the words of each frame and waits for those that don't come.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
static bool cacheOn = true; static std::map<uintptr_t, std::vector<uint8_t>> lines; static uint32_t seed = 1, evictEvery = 0;
static uint32_t rnd() { return seed = seed * 1664525u + 1013904223u; }
static void writeBack(uintptr_t l) { auto i = lines.find(l); if (i != lines.end()) memcpy((void*)l, i->second.data(), 32); }
static void evict() { if (evictEvery && !lines.empty() && rnd() / 65536 % evictEvery == 0) { auto i = lines.begin(); std::advance(i, rnd() / 65536 % lines.size()); writeBack(i->first); lines.erase(i); } }
template<class T> static T load(const T* a) { if (!cacheOn) return *a; evict(); const uintptr_t l = (uintptr_t)a & ~31ull; auto& v = lines[l]; if (v.empty()) { v.resize(32); memcpy(v.data(), (void*)l, 32); } T x; memcpy(&x, &v[(uintptr_t)a - l], sizeof x); return x; }
template<class T> static void store(T* a, T x) { if (!cacheOn) { *a = x; return; } evict(); const uintptr_t l = (uintptr_t)a & ~31ull; auto i = lines.find(l); if (i == lines.end()) *a = x; else memcpy(&i->second[(uintptr_t)a - l], &x, sizeof x); }
template<class T> struct Cell { T raw; operator T() const { return load(&raw); } Cell& operator=(T x) { store(&raw, x); return *this; } };
constexpr int kLists = 2000;
static uint32_t cleaned = 0; static void DCACHE_CleanByRange(uint32_t a, uint32_t n) { if ((a | n) & 31) { printf("FAIL cleaning %08x + %u is not on whole lines\n", a, n); exit(1); } for (uint32_t i = 0; i < n; i += 32) writeBack(a + i); cleaned += n; }

struct edma_tcd_t { Cell<uint32_t> SADDR; Cell<uint16_t> SOFF, ATTR; Cell<uint32_t> NBYTES, SLAST, DADDR; Cell<uint16_t> DOFF, CITER; Cell<uint32_t> DLAST_SGA; Cell<uint16_t> CSR, BITER; }; static_assert(sizeof(edma_tcd_t) == 32);
struct Tcd { uint32_t SADDR; uint16_t SOFF, ATTR; uint32_t NBYTES_MLNO; int32_t SLAST; uint32_t DADDR; uint16_t DOFF, CITER_ELINKNO; int32_t DLAST_SGA; uint16_t CSR, BITER_ELINKNO; };
static void tick(); struct Errors { uint32_t raw; operator uint32_t() const { tick(); return raw; } }; // time goes on while it is looked at
struct DMA_Type { uint32_t CR; Errors ERR; uint32_t ERQ; Tcd TCD[32]; }; static DMA_Type dma; static DMA_Type* const DMA0 = &dma;
static void tick(); static long polls = 0; static int stuck = 0; static uint32_t ms = 0;
enum Reg { rCR, rSR, rDER, rFCR, rFSR, rTCR, rTDR, rRDR, rPARAM };
struct Fifo { bool command; uint32_t v; }; static std::vector<Fifo> fifo; static uint32_t tcr = 7, bitsLeft = 0, frameBits = 0, fcr = 0, der = 0; static std::vector<uint32_t> chip; static long lateFrames = 0;
static uint32_t readReg(Reg r) { tick(); switch (r) { case rFSR: return fifo.size(); case rSR: return (bitsLeft || !fifo.empty()) ? 1u << 24 : 0; case rTCR: return tcr; case rFCR: return fcr; case rDER: return der; case rPARAM: return 4; default: return 0; } }
static void writeReg(Reg r, uint32_t v) { switch (r) { case rTCR: fifo.push_back({ true, v }); break; case rTDR: fifo.push_back({ false, v }); break; case rFCR: fcr = v; break; case rDER: der = v; break; case rCR: if (v & 0x100) { fifo.clear(); } if (v & 2) { fifo.clear(); bitsLeft = 0; } break; default: break; } }
template<Reg R> struct Port { uint32_t raw; operator uint32_t() const { return readReg(R); } Port& operator=(uint32_t v) { writeReg(R, v); return *this; } };
struct LPSPI_Type { Port<rCR> CR; Port<rSR> SR; Port<rDER> DER; Port<rFCR> FCR; Port<rFSR> FSR; Port<rTCR> TCR; Port<rTDR> TDR; Port<rRDR> RDR; Port<rPARAM> PARAM; }; static LPSPI_Type spi4; static LPSPI_Type* const LPSPI4 = &spi4;
static void tick()
{
    static int n = 0; polls++; if (n++ % 1000 == 0) ms++;
    if (polls > 3000000) { stuck++; throw 1; }
    if ((dma.ERQ & 32) && (der & 1) && fifo.size() <= (fcr & 15) && !(dma.CR & 32)) // one minor loop
    {
        Tcd& t = dma.TCD[5]; const uint32_t v = *(uint32_t*)(uintptr_t)t.SADDR; if (t.DADDR == (uint32_t)(uintptr_t)&spi4.TCR) fifo.push_back({ true, v }); else if (t.DADDR == (uint32_t)(uintptr_t)&spi4.TDR) fifo.push_back({ false, v }); else { dma.ERR.raw |= 32; dma.CR |= 32; return; }
        t.SADDR += (int16_t)t.SOFF; if (--t.CITER_ELINKNO == 0) { if (t.CSR & 16) { const uint32_t next = t.DLAST_SGA; memcpy((void*)&t, (void*)(uintptr_t)next, 32); } else { t.CITER_ELINKNO = t.BITER_ELINKNO; if (t.CSR & 8) dma.ERQ &= ~32u; } } // from memory, past the cache
    }
    if (!fifo.empty()) { const Fifo f = fifo.front(); if (f.command) { if (bitsLeft) return; tcr = f.v; } else { if (!bitsLeft) bitsLeft = (tcr & 0xFFF) + 1; if (tcr & (1u << 19)) { chip.push_back(f.v); bitsLeft -= bitsLeft < 32 ? bitsLeft : 32; } else bitsLeft = 0; } fifo.erase(fifo.begin()); }
}
#define assert(x) do { if (!(x)) { printf("FAIL assert %s\n", #x); exit(1); } } while (0)
#define assert32(x) ((void)0)
#include "generated_stubs.h"
#include "edma_functions.h"
#include "SpiBus_under_test.cpp"
static_assert(sizeof(void*) == 8);
int main(int argc, char** argv)
{
    static uint32_t words[2048] __attribute__((aligned(32))); const bool old = argc > 1 && !strcmp(argv[1], "--old"); int bad = 0;
    for (int run = 0; run < 3; run++) // no cache (as the emulator); a cache; a cache that other work empties now and then
    {
        cacheOn = run > 0; evictEvery = run == 2 ? 40 : 0; seed = 7; long wrong = 0, failures = 0, sent = 0, first = -1, longest = 0; stuck = 0; spiBus4 = SpiBus(); spiBus4.init(LPSPI4, 0, 0); // a fresh start
        for (int i = 0; i < kLists && stuck < 1; i++)
        {
            const uint32_t n = 48 + rnd() / 65536 % (2048 - 48 + 1); for (uint32_t k = 0; k < n; k++) words[k] = rnd(); chip.clear(); polls = 0; const uint32_t from = ms;
            try { if (!spiBus4.startWriteWords(words, n)) spiBus4.writeWords(words, n); while (!spiBus4.isWriteDone()) {} } catch (int) { first = i; break; }
            if (ms - from > (uint32_t)longest) longest = ms - from; sent++; if (spiBus4.takeWriteFailure()) failures++; else if (chip.size() != n || memcmp(chip.data(), words, n * 4)) { wrong++; if (first < 0) first = i; }
        }
        printf("%-42s %ld lists sent, %ld wrong, %ld given up, %s", run == 0 ? "no cache, as in the emulator:" : run == 1 ? "write-back cache, as on the Tracker:" : "the same, lines replaced at random:", sent, wrong, failures, stuck ? "WAITS FOR EVER" : "never stuck"); if (first >= 0) printf(" (first at list %ld)", first + 1); printf("\n");
        if (stuck || wrong || failures) bad++; fifo.clear(); lines.clear(); bitsLeft = 0; dma = {}; tcr = 7; fcr = der = 0; polls = 0;
    }
    if (old) return bad ? 0 : 1; // the version of v1.23.0 must fail
    // looked at only long after it has finished: that is no failure
    spiBus4 = SpiBus(); spiBus4.init(LPSPI4, 0, 0); polls = 0; bool ok2 = spiBus4.startWriteWords(words, 600); for (int i = 0; i < 90000; i++) tick(); ok2 = ok2 && spiBus4.isWriteDone() && !spiBus4.takeWriteFailure() && spiBus4.startWriteWords(words, 600); while (!spiBus4.isWriteDone()) {} printf("%-42s %s\n", "looked at late:", ok2 ? "no failure" : "WRONG"); bad += !ok2;
    // a transfer that stops half-way for any other reason: the bus must be free again soon, and later lists arrive
    spiBus4 = SpiBus(); spiBus4.init(LPSPI4, 0, 0); cacheOn = true; polls = 0; chip.clear(); for (auto& w : words) w = rnd(); bool ok = spiBus4.startWriteWords(words, 700); for (int i = 0; i < 300; i++) tick(); dma.ERQ &= ~32u; const uint32_t from = ms;
    try { while (!spiBus4.isWriteDone()) {} ok = ok && spiBus4.takeWriteFailure(); const uint32_t took = ms - from; chip.clear(); if (!spiBus4.startWriteWords(words, 700)) spiBus4.writeWords(words, 700); while (!spiBus4.isWriteDone()) {} ok = ok && chip.size() == 700 && !memcmp(chip.data(), words, 2800); printf("%-42s free after %u ms, the next list %s\n", "a transfer that stops half-way:", took, ok ? "arrives" : "IS WRONG"); } catch (int) { ok = false; printf("a transfer that stops half-way: WAITS FOR EVER\n"); }
    return bad || !ok;
}
