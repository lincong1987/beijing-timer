#pragma once

#include <windows.h>

namespace beijing_clock {

// 矢量图标绘制（GDI+）。所有 rect 为设备像素坐标。
void gdiplus_init();
void gdiplus_shutdown();

void draw_icon_settings_dots(HDC dc, RECT rect, COLORREF color);
void draw_icon_close(HDC dc, RECT rect, COLORREF color, float stroke_px);
void draw_icon_chevron(HDC dc, RECT rect, bool left, COLORREF color, float stroke_px);
void draw_toggle_switch(HDC dc, RECT rect, bool on, COLORREF accent, COLORREF track_off);

} // namespace beijing_clock
