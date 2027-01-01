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
    const int kRuler = 14, middle = posY + (height - kRuler) / 2, tall = (height - kRuler) / 2 - 3;
    API_SAVE_CONTEXT();
    API_COLOR(colors[4]);
    API_LINE_WIDTH(8);
    API_BEGIN(LINES); // silence, and a mark for every wave of the table
    API_VERTEX2F(posX, middle);
    API_VERTEX2F(posX + width, middle);
    const int base = posY + height - 2;
    for (int i = 0; i < data->waves; i++)
    {
        const int x = posX + 2 + (width - 4) * i / (data->waves > 1 ? data->waves - 1 : 1);
        API_VERTEX2F(x, base - 5);
        API_VERTEX2F(x, base);
    }
    API_END();
    API_COLOR(colors[5]);
    API_LINE_WIDTH(20);
    API_BEGIN(LINE_STRIP);
    for (int i = 0; i < strWaveView::kPoints; i++)
        API_VERTEX2F(posX + width * i / (strWaveView::kPoints - 1), middle - data->points[i] * tall / 127);
    API_END();
    const int at = posX + 2 + (width - 4) * data->place / 127; // where the sound is now
    API_LINE_WIDTH(40);
    API_BEGIN(LINES);
    API_VERTEX2F(at, base - 9);
    API_VERTEX2F(at, base);
    API_END();
    API_RESTORE_CONTEXT();
}
