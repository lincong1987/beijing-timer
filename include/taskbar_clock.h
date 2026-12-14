#pragma once

#include <windows.h>

#include "app_geometry.h"

struct IUIAutomation;

namespace beijing_clock {

struct TaskbarClockInfo {
    bool found{};
    bool taskbar_visible{};
    PixelRect clock_rect{};
    PixelRect taskbar_rect{};
    HWND taskbar_hwnd{};
};

struct TaskbarAppearance {
    COLORREF bg{};
    COLORREF hover_bg{};
    COLORREF text{};
    bool is_light{};
};

class TaskbarClockLocator {
public:
    TaskbarClockLocator() = default;
    ~TaskbarClockLocator();
    TaskbarClockLocator(const TaskbarClockLocator&) = delete;
    TaskbarClockLocator& operator=(const TaskbarClockLocator&) = delete;

    TaskbarClockInfo locate(UINT fallback_dpi);

private:
    bool ensure_uia();
    bool locate_win11_clock(HWND tray, PixelRect tray_rect, PixelRect& out_rect);

    IUIAutomation* uia_{};
};

bool is_system_taskbar_light();
TaskbarAppearance sample_taskbar_appearance(const TaskbarClockInfo& info);
bool is_fullscreen_active_on_monitor(HWND tray_hwnd, HWND clock_hwnd, HWND calendar_hwnd);
bool is_window_above(HWND upper, HWND lower);
void open_windows_notification_center();

} // namespace beijing_clock
