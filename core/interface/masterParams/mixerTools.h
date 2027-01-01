#ifndef INTERFACE_MIXERTOOLS_H_
#define INTERFACE_MIXERTOOLS_H_

// Twisted: Ducking (TG-126, 127) and mixer snapshots (TG-133). Opened from Master with Shift and the Limiter or EQ button.

#include "MixerScenes.h"
#include "core/modulesBase.h"

class cMixerTools : public ModuleBase
{
  public:
    enum Page : uint8_t { kDucking, kSnapshots };
    void update() override;
    void start(uint32_t page) override;
    void stop() override;
    void initDisplayControls() override;
    void destroyDisplayControls() override {}

    void press(int button);
    void turn(int value);
    void move(int by) { selected[page] = (uint8_t)((selected[page] + 8 + by) % 8); refresh(); }
    void choose(int scene, bool come);
    void refresh() { wantRefresh = true; }

  private:
    void showPage();
    void showValues();
    void store();

    bool wantRefresh = false, sureToStore = false;
    uint8_t page = kDucking, target = 8, scene = 0;
    uint8_t selected[2] = { 0, 0 };
    int shownWaiting = -1, shownLast = -1;
    hControl label[8], text[4];
    hControl frame = -1, background = -1;
};

extern cMixerTools mixerTools;

#endif
