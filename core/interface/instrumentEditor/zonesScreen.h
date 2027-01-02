#pragma once
// Twisted (v1.27.0, TG-120): the zones of a multisample instrument. Opened from Instrument Parameters with Shift and Tune.
#ifdef PLATFORM_IMX
#include "KeyZones.h"
#include "core/modulesBase.h"

class cZonesScreen : public ModuleBase
{
  public:
    void update() override;
    void start(uint32_t options) override;
    void stop() override;
    void initDisplayControls() override;
    void destroyDisplayControls() override {}

    void press(int button);
    void turn(int value);
    bool isBusy() const { return loading; }
    void move(int by) { selected[page] = (uint8_t)((selected[page] + 8 + by) % 8); refresh(); }
    void heard(int note); // a pad: the zone that plays it is shown
    void refresh() { wantRefresh = true; }

  private:
    void showPage();
    void showValues();
    void store(const key_zones::Map& map);
    void autoMap();
    void copySound();
    void toCard(int button);
    void look(); // for the multisamples on the card
    void findRoot(); // of the zone, by listening
    int lastLikeHead() const; // the head and the instruments behind it that belong together by name

    bool wantRefresh = false, sure = false;
    uint8_t page = 0, head = 0, zone = 0, last = 0;
    uint8_t selected[3] = { 0, 0, 0 };
    bool loading = false; // the samples are read again
    int16_t onCard = 0, chosen = 0;
    hControl label[8], text[4];
    uint8_t played = 255;
    hControl frame = -1, background = -1, picture = -1;
};
extern cZonesScreen zonesScreen;
#endif
