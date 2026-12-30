#ifndef LIBS_NEWDISPLAY_IMGCONTROL_H_
#define LIBS_NEWDISPLAY_IMGCONTROL_H_

#include "displayControls.h"

//--------------------------------------------------------------------
//--------------------------------------------------------------------
//--------------------------------------------------------------------
class cImg : public cDisplayControl
{
  public:
    cImg(strControlProperties* properties = nullptr);
    virtual ~cImg();

    virtual void update();

    virtual void setStyle(uint32_t style);
    virtual void setText(const char* text);
    virtual void setValue(int value);
    virtual void setColors(const uint32_t* colors);
    virtual void setData(void* data);

    uint16_t textStyle;
    int16_t textFont;
#ifdef PLATFORM_IMX
    const uint8_t* ringHeadRow = nullptr; // rows of a text picture as a ring: the row at the top (CE-031)
#endif
};

#endif
