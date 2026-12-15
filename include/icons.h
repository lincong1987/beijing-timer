#pragma once

#include <windows.h>

namespace beijing_clock {

// 使用当前 HDC 的坐标映射绘制 GDI+ 图形。
void gdiplus_init();
void gdiplus_shutdown();

void draw_icon_settings_dots(HDC dc, RECT rect, COLORREF color);
void draw_icon_close(HDC dc, RECT rect, COLORREF color, float stroke_px);
void draw_icon_chevron(HDC dc, RECT rect, bool left, COLORREF color, float stroke_px);
void draw_toggle_switch(HDC dc, RECT rect, float position, COLORREF track_color);
void draw_round_box(HDC dc, RECT rect, int diameter, COLORREF fill, COLORREF edge);
void draw_fade(HDC dc, RECT rect, COLORREF color, int alpha);

} // namespace beijing_clock
