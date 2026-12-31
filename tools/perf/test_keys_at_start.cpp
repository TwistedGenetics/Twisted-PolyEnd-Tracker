#include <cstdint>
#include <cstdio>
#include <deque>
static uint32_t us = 0; static uint32_t millis() { return us / 1000; }
#define GPIO2 0
#define BOARD_INITPINS_BUTTONS_INTERRUPT_GPIO_PIN_MASK 1
#define BOARD_INITPINS_PADS_INTERRUPT_GPIO_PIN_MASK 1
static uint32_t GPIO_GetPinsInterruptFlags(int) { return 1; } static void GPIO_ClearPinsInterruptFlags(int, uint32_t) {}
extern "C" void GPIO2_Combined_16_31_IRQHandler();
// The chip. again: INT falls again 50 us after it was cleared while events are waiting (the data sheet with INT_CFG); without: not
static struct Chip
{
    uint8_t cfg = 0, stat = 0, rows = 0; std::deque<uint8_t> events; bool down = false, seen = false, low = false, again = false; uint32_t since = 0, clearedAt = 0; bool cleared = false;
    void line() { const bool l = (cfg & 1) && (stat & 1); if (l && !low) { low = l; GPIO2_Combined_16_31_IRQHandler(); } low = l; }
    void key(bool d) { down = d; since = us; }
    void run() { if (rows && down != seen && us - since > 50) { seen = down; events.push_back((down ? 0x80 : 0) | 22); stat |= 1; } if (cleared && us - clearedAt > 50) { cleared = false; if (again && !events.empty()) stat |= 1; } line(); }
    void write(uint8_t r, uint8_t v) { if (r == 0x1D) { if (!rows) since = us; rows = v; } if (r == 1) cfg = v; if (r == 2) { stat &= ~v; cleared = true; clearedAt = us; } line(); }
    uint8_t read(uint8_t r) { if (r == 1) return cfg; if (r == 3) return events.size(); if (r == 4) { if (events.empty()) return 0; auto e = events.front(); events.pop_front(); return e; } return 0; }
} chip;
static void pass(uint32_t n) { for (uint32_t i = 0; i < n; i += 5) { us += 5; chip.run(); } }
struct I2cBusController { enum class OperationResult { kOK, kError }; OperationResult sendData(uint8_t, uint32_t r, uint32_t, void* d, uint32_t) { pass(75); chip.write(r, *(uint8_t*)d); return OperationResult::kOK; } OperationResult receiveData(uint8_t, uint32_t r, uint32_t, void* d, uint32_t) { pass(100); *(uint8_t*)d = chip.read(r); return OperationResult::kOK; } void init() {} void unblockBus() {} } bus;
struct I2cDevice { I2cBusController* i2cBusController = &bus; virtual bool update() = 0; };
#include "Keys.h"
#include "Keys.cpp"
static Keys* k; static int pushes, releases; static void isr() { k->keyInt = 1; } static uint8_t table[80];
int main()
{
    int bad = 0; for (auto& t : table) t = 255; table[21] = 29; for (int i = 0; i < 21; i++) table[i] = i;
    for (int again = 0; again < 2; again++) for (int warm = 0; warm < 2; warm++) for (int held = 0; held < 2; held++)
    {
        chip = Chip(); chip.again = again; us = 1000; Keys keys; k = &keys; pushes = releases = 0; buttonsInterruptHandler = nullptr;
        if (warm) { chip.rows = 255; chip.cfg = 0xB9; } // restarted without the chip losing its power
        if (held) chip.key(true); pass(200000);
        keys.setOnPush([](uint8_t) { pushes++; }); keys.setOnRelease([](uint8_t) { releases++; }); keys.setOnHold([](uint8_t) {});
        keys.begin(255, 511, 0x39, table); keys.enableInterrupt(isr, Keys::kButtons);
        const auto run = [&](int ms) { for (int i = 0; i < ms * 2; i++) { pass(500); keys.update(); } };
        run(600); const bool at600 = keys.isButtonPressed(29); const int p0 = pushes; chip.key(false); run(300); const bool after = keys.isButtonPressed(29); chip.key(true); run(100); const bool later = keys.isButtonPressed(29); chip.key(false); run(20000); chip.key(true); run(50); const bool late = keys.isButtonPressed(29); chip.key(false); run(50);
        const bool ok = at600 == !!held && p0 == held && !after && later && late && pushes == held + 2 && releases == pushes; bad += !ok;
        printf("%s  %s, %s, INT %s: %s after 0.6 s, %d presses, %d releases\n", ok ? "ok  " : "MISS", held ? "held at the start" : "not held", warm ? "restarted" : "switched on", again ? "falls again" : "stays quiet", at600 ? "seen" : "not seen", pushes, releases);
    }
    return bad != 0;
}
