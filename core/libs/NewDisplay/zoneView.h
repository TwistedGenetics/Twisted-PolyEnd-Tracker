#pragma once
// Twisted (TG-120): a keyboard, and above it the zones of a multisample: where they lie by key and by loudness
#include "displayControls.h"

struct strZoneView
{
    static constexpr int kZones = 16, kLow = 12, kHigh = 119; // the notes that are drawn
    struct Zone
    {
        uint8_t low, high, soft, loud, root;
    } zone[kZones];
    uint8_t count;
    uint8_t selected;
    uint8_t played; // the last pad; 255: none
};

class ZoneView : public cDisplayControl
{
  public:
    ZoneView(strControlProperties* properties);
    void update() override;
    void setStyle(uint32_t s) override { style = s; }
    void setText(const char* t) override { text = t; }
    void setValue(int v) override { value = v; }
    void setColors(const uint32_t* c) override { colors = c; }
    void setData(void* d) override { data = static_cast<const strZoneView*>(d); }

  private:
    const strZoneView* data;
};
