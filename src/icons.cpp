#include "icons.h"

#include <windows.h>
#include <objidl.h>
#ifndef GDIPVER
#define GDIPVER 0x0110
#endif
#include <gdiplus.h>
#include <gdipluscolor.h>
#include <algorithm>

namespace beijing_clock {
namespace {

ULONG_PTR g_token = 0;

Gdiplus::Color to_color(COLORREF c, int alpha = 255) {
    return Gdiplus::Color(static_cast<BYTE>(alpha), GetRValue(c), GetGValue(c), GetBValue(c));
}

void setup_graphics(Gdiplus::Graphics& graphics) {
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
}

float center(RECT rect, bool horizontal) {
    return horizontal ? (rect.left + rect.right) / 2.0f : (rect.top + rect.bottom) / 2.0f;
}

} // namespace

void gdiplus_init() {
    if (g_token) return;
    Gdiplus::GdiplusStartupInput input{};
    Gdiplus::GdiplusStartup(&g_token, &input, nullptr);
}

void gdiplus_shutdown() {
    if (!g_token) return;
    Gdiplus::GdiplusShutdown(g_token);
    g_token = 0;
}

void draw_icon_settings_dots(HDC dc, RECT rect, COLORREF color) {
    Gdiplus::Graphics graphics(dc);
    setup_graphics(graphics);
    const float diameter = (rect.right - rect.left) / 5.0f;
    Gdiplus::SolidBrush brush(to_color(color));
    const float cy = center(rect, false);
    for (int i = 0; i < 3; ++i) {
        const float cx = rect.left + (rect.right - rect.left) * (i + 1) / 4.0f;
        const float x = cx - diameter / 2.0f;
        const float y = cy - diameter / 2.0f;
        graphics.FillEllipse(&brush, x, y, diameter, diameter);
    }
}

void draw_icon_close(HDC dc, RECT rect, COLORREF color, float stroke_px) {
    Gdiplus::Graphics graphics(dc);
    setup_graphics(graphics);
    Gdiplus::Pen pen(to_color(color), stroke_px);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    const float inset = (rect.right - rect.left) * 0.30f;
    const float x1 = rect.left + inset;
    const float x2 = rect.right - inset;
    const float y1 = rect.top + inset;
    const float y2 = rect.bottom - inset;
    graphics.DrawLine(&pen, x1, y1, x2, y2);
    graphics.DrawLine(&pen, x2, y1, x1, y2);
}

void draw_icon_chevron(HDC dc, RECT rect, bool left, COLORREF color, float stroke_px) {
    Gdiplus::Graphics graphics(dc);
    setup_graphics(graphics);
    Gdiplus::Pen pen(to_color(color), stroke_px);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    const float inset_x = (rect.right - rect.left) * 0.35f;
    const float mid_y = center(rect, false);
    const float half_height = (rect.bottom - rect.top) * 0.22f;
    const float tip_x = left ? rect.left + inset_x : rect.right - inset_x;
    const float back_x = left ? rect.right - inset_x : rect.left + inset_x;
    graphics.DrawLine(&pen, back_x, mid_y - half_height, tip_x, mid_y);
    graphics.DrawLine(&pen, tip_x, mid_y, back_x, mid_y + half_height);
}

void draw_toggle_switch(HDC dc, RECT rect, float position, COLORREF track_color) {
    Gdiplus::Graphics graphics(dc);
    setup_graphics(graphics);
    const float height = static_cast<float>(rect.bottom - rect.top);
    const float width = static_cast<float>(rect.right - rect.left);
    const float radius = height / 2.0f;
    Gdiplus::SolidBrush track(to_color(track_color));
    graphics.FillEllipse(&track, static_cast<Gdiplus::REAL>(rect.left), static_cast<Gdiplus::REAL>(rect.top), height, height);
    graphics.FillEllipse(&track, static_cast<Gdiplus::REAL>(rect.right) - height, static_cast<Gdiplus::REAL>(rect.top), height, height);
    graphics.FillRectangle(&track, static_cast<Gdiplus::REAL>(rect.left) + radius, static_cast<Gdiplus::REAL>(rect.top),
                           width - height, height);
    const float knob = height - 3.0f;
    const float knob_x = rect.left + 1.5f + position * (width - height);
    Gdiplus::SolidBrush knob_brush(Gdiplus::Color(255, 245, 245, 245));
    graphics.FillEllipse(&knob_brush, knob_x, static_cast<Gdiplus::REAL>(rect.top) + 1.5f, knob, knob);
}

void draw_round_box(HDC dc, RECT rect, int diameter, COLORREF fill, COLORREF edge) {
    Gdiplus::Graphics graphics(dc);
    setup_graphics(graphics);
    const float stroke = fill == edge ? 0.0f : fill == CLR_INVALID ? 1.4f : 1.0f;
    const float x = rect.left + stroke / 2;
    const float y = rect.top + stroke / 2;
    const float w = rect.right - rect.left - stroke;
    const float h = rect.bottom - rect.top - stroke;
    const float d = std::min({static_cast<float>(diameter), w, h});
    if (d <= 0) return;
    Gdiplus::GraphicsPath path;
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
    if (fill != CLR_INVALID) {
        Gdiplus::SolidBrush brush(to_color(fill));
        graphics.FillPath(&brush, &path);
    }
    if (stroke > 0) {
        Gdiplus::Pen pen(to_color(edge), stroke);
        graphics.DrawPath(&pen, &path);
    }
}

void draw_fade(HDC dc, RECT rect, COLORREF color, int alpha) {
    Gdiplus::Graphics graphics(dc);
    Gdiplus::SolidBrush brush(to_color(color, alpha));
    graphics.FillRectangle(&brush, static_cast<int>(rect.left), static_cast<int>(rect.top),
                           static_cast<int>(rect.right - rect.left), static_cast<int>(rect.bottom - rect.top));
}

} // namespace beijing_clock
