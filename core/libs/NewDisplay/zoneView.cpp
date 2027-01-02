#include "zoneView.h"

#include "FT812.h"
#include "display.h"

#include <algorithm>

ZoneView::ZoneView(strControlProperties* p)
  : cDisplayControl(controlIdZoneView, 1)
  , data(static_cast<const strZoneView*>(p->data))
{
    colors = p->colors != nullptr ? p->colors : display.getTheme().activeListColors;
    style = p->style;
    posX = p->x;
    posY = p->y;
    width = p->w;
    height = p->h;
}

void ZoneView::update()
{
    if (data == nullptr || data->count == 0)
        return;
    constexpr int kNotes = strZoneView::kHigh - strZoneView::kLow + 1, kKeys = 62;
    const int top = posY, keys = posY + height - kKeys, tall = keys - top - 6;
    const auto left = [&](int note) { return posX + (std::clamp<int>(note, strZoneView::kLow, strZoneView::kHigh + 1) - strZoneView::kLow) * width / kNotes; };
    const auto isBlack = [](int note) { const int s = note % 12; return s == 1 || s == 3 || s == 6 || s == 8 || s == 10; };
    API_SAVE_CONTEXT();
    API_LINE_WIDTH(16);
    for (int pass = 0; pass < 2; pass++) // the chosen one last, it lies on top
        for (int i = 0; i < data->count; i++)
        {
            const strZoneView::Zone& z = data->zone[i];
            if ((i == data->selected) != (pass == 1) || z.high < strZoneView::kLow || z.low > strZoneView::kHigh)
                continue;
            const int x = left(z.low) + 2, w = std::max(left(z.high + 1) - 2, x + 2);
            const int y = top + tall * (100 - z.loud) / 100 + 2, h = std::max(top + tall * (z.soft > 0 ? 101 - z.soft : 100) / 100 - 2, y + 2);
            API_COLOR(colors[pass == 1 ? 5 : 3]);
            API_BEGIN(RECTS);
            API_VERTEX2F(x, y);
            API_VERTEX2F(w, h);
            API_END();
            if (pass == 1)
                continue;
            API_COLOR(colors[2]);
            API_BEGIN(LINE_STRIP);
            API_VERTEX2F(x, y);
            API_VERTEX2F(w, y);
            API_VERTEX2F(w, h);
            API_VERTEX2F(x, h);
            API_VERTEX2F(x, y);
            API_END();
        }
    API_COLOR(0xC0C0C0); // the white keys as one, lines between them, the black ones on top
    API_BEGIN(RECTS);
    API_VERTEX2F(posX, keys);
    API_VERTEX2F(posX + width, posY + height);
    API_END();
    API_COLOR(0x202020);
    API_LINE_WIDTH(8);
    API_BEGIN(LINES);
    for (int n = strZoneView::kLow + 1; n <= strZoneView::kHigh; n++)
        if (n % 12 == 0 || n % 12 == 5)
        {
            API_VERTEX2F(left(n), keys);
            API_VERTEX2F(left(n), posY + height);
        }
    API_END();
    API_LINE_WIDTH(16);
    API_BEGIN(RECTS);
    for (int n = strZoneView::kLow; n <= strZoneView::kHigh; n++)
        if (isBlack(n))
        {
            API_VERTEX2F(left(n) + 1, keys);
            API_VERTEX2F(left(n + 1) - 1, keys + kKeys * 3 / 5);
        }
    API_END();
    const auto mark = [&](int note, int at)
    {
        API_BEGIN(RECTS);
        API_VERTEX2F(left(note) + 1, keys + at);
        API_VERTEX2F(left(note + 1) - 1, keys + at + 14);
        API_END();
    };
    if (data->selected < data->count) // the root of the chosen one
    {
        API_COLOR(colors[5]);
        mark(data->zone[data->selected].root, kKeys - 18);
    }
    if (data->played != 255)
    {
        API_COLOR(0x00C000);
        mark(data->played, kKeys / 2 - 8);
    }
    API_RESTORE_CONTEXT();
}
