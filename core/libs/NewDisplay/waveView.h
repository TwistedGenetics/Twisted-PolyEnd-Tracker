#pragma once
// Twisted (TG-112, 113): one wave of a wavetable, and where in the table it is; or the shape of an envelope (TG-115)
#include "displayControls.h"

struct strWaveView
{
    static constexpr int kPoints = 64;
    int8_t points[kPoints]; // -127 to 127
    uint8_t place;          // 0 to 127, from the first wave to the last
    uint8_t waves;          // 0: nothing to show
    uint8_t envelope;       // 1: the points are an envelope, 0 to 127, and place is the part that the knob makes (TG-115)
};

class WaveView : public cDisplayControl
{
  public:
    WaveView(strControlProperties* properties);
    void update() override;
    void setStyle(uint32_t s) override { style = s; }
    void setText(const char* t) override { text = t; }
    void setValue(int v) override { value = v; }
    void setColors(const uint32_t* c) override { colors = c; }
    void setData(void* d) override { data = static_cast<const strWaveView*>(d); }

  private:
    const strWaveView* data;
};
