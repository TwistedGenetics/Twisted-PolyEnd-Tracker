#include "waveView.h"

#include "FT812.h"
#include "display.h"

WaveView::WaveView(strControlProperties* p)
  : cDisplayControl(controlIdWaveView, 1)
  , data(static_cast<const strWaveView*>(p->data))
{
    colors = p->colors != nullptr ? p->colors : display.getTheme().activeListColors;
    style = p->style;
    posX = p->x;
    posY = p->y;
    width = p->w;
    height = p->h;
}

void WaveView::update()
{
    if (data == nullptr || data->waves == 0)
        return;
    constexpr int kRuler = 20;
    const bool envelope = data->envelope != 0;
    const int left = posX + 5, wide = width - 10, tall = envelope ? wide * 3 / 2 : wide / 2, middle = posY + height / 2 + (envelope ? tall / 2 : 0), base = middle + (envelope ? 0 : tall) + kRuler;
    API_SAVE_CONTEXT();
    API_COLOR(colors[3]); // as a list's
    API_LINE_WIDTH(16);
    API_BEGIN(RECTS);
    API_VERTEX2F(posX, posY);
    API_VERTEX2F(posX + width, posY + height);
    API_END();
    API_COLOR(colors[2]);
    API_LINE_WIDTH(8);
    API_BEGIN(LINES); // silence, and a mark for every wave of the table
    API_VERTEX2F(left, middle);
    API_VERTEX2F(left + wide, middle);
    for (int i = 0; i < data->waves && !envelope; i++)
    {
        const int x = left + wide * i / (data->waves > 1 ? data->waves - 1 : 1);
        API_VERTEX2F(x, base - 5);
        API_VERTEX2F(x, base);
    }
    API_END();
    API_COLOR(colors[5]);
    API_LINE_WIDTH(20);
    API_BEGIN(LINE_STRIP);
    for (int i = 0; i < strWaveView::kPoints; i++)
        API_VERTEX2F(left + wide * i / (strWaveView::kPoints - 1), middle - data->points[i] * tall / 127);
    API_END();
    const int at = left + wide * data->place / 127; // where the sound is now
    API_LINE_WIDTH(40);
    API_BEGIN(LINES);
    API_VERTEX2F(at, base - 9);
    API_VERTEX2F(at, base);
    API_END();
    API_RESTORE_CONTEXT();
}
