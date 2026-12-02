// Host test for the Phase 1 profiler logic (not built into firmware)
#include <cassert>
#include <cstdio>
#include <cstdlib>
#define private public
#include "Profiler.h"
#undef private
#include "Tracker.h"

struct FakeTimer : Timer {
    uint32_t now = 0;
    uint32_t millis() override { return now / 600000u; }
    uint32_t micros() override { return now / 600u; }
    void delay(int) override {}
    uint32_t clockCycles() override { return now; }
    uint32_t clockCyclesPerUs() override { return 600; }
};
Tracker* Tracker::getInstance() { return nullptr; }
uint16_t AudioStream::memory_used_max = 0;

static FakeTimer ft;
static Profiler* fresh() {
    Profiler* p = new Profiler;
    p->cyclesPerMicro = 600;
    p->setPeriod(128);
#ifdef TWISTED_PERF
    p->histogram = (uint32_t*)calloc(Profiler::kHistBins, 4);
#endif
    p->timer = &ft;
    return p;
}
static void block(Profiler* p, uint32_t cyclesUsed, uint32_t gapAfter) {
    p->startMeasuringAudio(); ft.now += cyclesUsed; p->stopMeasuringAudio(128); ft.now += gapAfter;
}
int main() {
    int fails = 0;
#define CHECK(c) do { if(!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while(0)
    Profiler* p = fresh();
    // period: 128 / 44100 * 600 MHz
    CHECK(p->periodCycles == 1741497u);
    CHECK(p->ceilingCycles == 1393197u);
    // 1: nothing measured -> zeros, no division by zero
    Profiler::AudioProcessorUsage u{1,1,1,1,1};
    p->getAudioProcessingUsagePercent(u); CHECK(u.average==0 && u.maximum==0);
    // 2: counter wrap
    ft.now = 0xFFFFFF00u; block(p, 5000, 0);
    Profiler::AudioSnapshot s; CHECK(p->getAudioSnapshot(s)); CHECK(s.lastCycles == 5000u);
    // 3: reset is a request, applied by the next block
    p->resetMeasuringAudio(); CHECK(p->getAudioSnapshot(s) && s.blocks == 1);
    const uint32_t P = p->periodCycles;
    // 4: 1000 blocks: 990 x 10 %, 9 x 50 %, 1 x 90 %; regular interval
    for (int i = 0; i < 1000; i++) {
        uint32_t c = i < 990 ? P/10 : (i < 999 ? P/2 : P*9/10);
        block(p, c, P - c);
    }
    CHECK(p->getAudioSnapshot(s)); CHECK(s.blocks == 1000);
    CHECK(s.overruns == 0); CHECK(s.overCeiling == 1); CHECK(s.lateCallbacks == 0);
    p->getAudioProcessingUsagePercent(u);
    CHECK(u.maximum == 89); CHECK(u.minimum == 9 || u.minimum == 10);
#ifdef TWISTED_PERF
    printf("p50 %u p99 %u p99.9 %u (tenths of %%)\n", p->audioPercentileTenths(500), p->audioPercentileTenths(990), p->audioPercentileTenths(999));
    CHECK(p->audioPercentileTenths(990) == 100);
    CHECK(p->audioPercentileTenths(999) == 500);
    CHECK(p->audioPercentileTenths(1000) == 900);
#endif
    // 5: an overrun and a late callback
    block(p, P + 100, 0);           // longer than the period
    block(p, 1000, 2 * P);          // then a gap of 2 periods before the next start
    block(p, 1000, 0);
    CHECK(p->getAudioSnapshot(s)); CHECK(s.overruns == 1); CHECK(s.lateCallbacks == 1);
    // 6: render mode skip does not make the next interval late
    p->audioCallbackSkipped(); ft.now += 10 * P; block(p, 1000, 0);
    CHECK(p->getAudioSnapshot(s)); CHECK(s.lateCallbacks == 1);
    // 7: 64-bit sum: 3 million blocks at 99 % of the period
    Profiler* q = fresh();
    for (int i = 0; i < 3000000; i++) block(q, P*99/100, P - P*99/100);
    CHECK(q->getAudioSnapshot(s)); CHECK(s.sumCycles > 0xFFFFFFFFull);
    q->getAudioProcessingUsagePercent(u); CHECK(u.average == 98 || u.average == 99);
    // 8: tempMax reset request
    q->getAudioProcessingUsagePercent(u, true); block(q, P/4, 0);
    q->getAudioProcessingUsagePercent(u); CHECK(u.tempMaximum == 24); CHECK(u.maximum == 98 || u.maximum == 99);
    // 9: a writer mid-update makes the reader fail rather than tear
    q->sequence = q->sequence + 1; CHECK(!q->getAudioSnapshot(s)); q->sequence = q->sequence + 1;
    CHECK(q->getAudioSnapshot(s));
    printf(fails ? "%d FAILED\n" : "all profiler checks passed\n", fails);
    return fails != 0;
}
