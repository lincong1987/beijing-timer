#pragma once

#include <algorithm>

namespace beijing_clock {

struct PixelRect {
    int left{};
    int top{};
    int right{};
    int bottom{};
};

struct EdgeContact {
    bool left{};
    bool top{};
    bool right{};
    bool bottom{};

    bool any() const { return left || top || right || bottom; }
};

inline int scale_design_px(int value, unsigned dpi) {
    return static_cast<int>((static_cast<long long>(value) * dpi + 48) / 96);
}

inline int unscale_pixel(int value, unsigned dpi) {
    return dpi == 0 ? value : static_cast<int>((static_cast<long long>(value) * 96 + dpi / 2) / dpi);
}

inline EdgeContact detect_edge_contact(PixelRect rect, PixelRect work_area) {
    return {rect.left <= work_area.left, rect.top <= work_area.top,
            rect.right >= work_area.right, rect.bottom >= work_area.bottom};
}

inline PixelRect clamp_rect_to_work_area(PixelRect rect, PixelRect work_area) {
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int max_left = std::max(work_area.left, work_area.right - width);
    const int max_top = std::max(work_area.top, work_area.bottom - height);
    rect.left = std::clamp(rect.left, work_area.left, max_left);
    rect.top = std::clamp(rect.top, work_area.top, max_top);
    rect.right = rect.left + width;
    rect.bottom = rect.top + height;
    return rect;
}

inline PixelRect snap_to_contact(PixelRect rect, PixelRect work_area, EdgeContact contact) {
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    if (contact.left) rect.left = work_area.left;
    else if (contact.right) rect.left = work_area.right - width;
    if (contact.top) rect.top = work_area.top;
    else if (contact.bottom) rect.top = work_area.bottom - height;
    rect.right = rect.left + width;
    rect.bottom = rect.top + height;
    return rect;
}

inline PixelRect compute_taskbar_overlay_rect(PixelRect clock_rect, PixelRect taskbar_rect) {
    if (clock_rect.right <= clock_rect.left || clock_rect.bottom <= clock_rect.top ||
        taskbar_rect.right <= taskbar_rect.left || taskbar_rect.bottom <= taskbar_rect.top) {
        return {};
    }
    PixelRect result{
        std::max(clock_rect.left, taskbar_rect.left),
        std::max(clock_rect.top, taskbar_rect.top),
        std::min(clock_rect.right, taskbar_rect.right),
        std::min(clock_rect.bottom, taskbar_rect.bottom),
    };
    if (result.top == taskbar_rect.top && result.bottom - result.top > 2) {
        result.top += 1;
    }
    if (result.right - result.left < 16 || result.bottom - result.top < 12) {
        return {};
    }
    return result;
}

inline bool is_taskbar_rect_visible(PixelRect taskbar_rect, PixelRect monitor_rect) {
    const int left = std::max(taskbar_rect.left, monitor_rect.left);
    const int top = std::max(taskbar_rect.top, monitor_rect.top);
    const int right = std::min(taskbar_rect.right, monitor_rect.right);
    const int bottom = std::min(taskbar_rect.bottom, monitor_rect.bottom);
    return (right - left) > 8 && (bottom - top) > 8;
}

inline bool is_rect_covering_monitor(PixelRect window_rect, PixelRect monitor_rect) {
    return window_rect.left <= monitor_rect.left &&
           window_rect.top <= monitor_rect.top &&
           window_rect.right >= monitor_rect.right &&
           window_rect.bottom >= monitor_rect.bottom;
}

inline PixelRect compute_calendar_popup_rect(PixelRect anchor_rect, PixelRect work_area,
                                             int width, int height, int margin,
                                             bool cover_system_clock, int dock_side) {
    int x{};
    int y{};
    if (cover_system_clock) {
        x = work_area.right - width - margin;
        y = work_area.bottom - height - margin;
    } else {
        const int anchor_width = anchor_rect.right - anchor_rect.left;
        if (dock_side == 1) x = anchor_rect.right + margin;
        else if (dock_side == 2) x = anchor_rect.left - width - margin;
        else x = anchor_rect.left + anchor_width / 2 - width / 2;
        y = anchor_rect.top + (anchor_rect.bottom - anchor_rect.top) / 2 - height / 2;
    }
    return clamp_rect_to_work_area({x, y, x + width, y + height}, work_area);
}

inline PixelRect resize_popup_preserving_bounds(PixelRect current_rect, PixelRect work_area,
                                                int new_width, int new_height, int margin) {
    const int avail_w = work_area.right - work_area.left;
    const int avail_h = work_area.bottom - work_area.top;
    const PixelRect safe{
        new_width + 2 * margin <= avail_w ? work_area.left + margin : work_area.left,
        new_height + 2 * margin <= avail_h ? work_area.top + margin : work_area.top,
        new_width + 2 * margin <= avail_w ? work_area.right - margin : work_area.right,
        new_height + 2 * margin <= avail_h ? work_area.bottom - margin : work_area.bottom,
    };
    const int edge_snap = margin + 32;
    const bool anchor_right = (work_area.right - current_rect.right) <= edge_snap;
    const bool anchor_bottom = (work_area.bottom - current_rect.bottom) <= edge_snap;
    const int left = anchor_right ? (current_rect.right - new_width) : current_rect.left;
    const int top = anchor_bottom ? (current_rect.bottom - new_height) : current_rect.top;
    return clamp_rect_to_work_area({left, top, left + new_width, top + new_height}, safe);
}

} // namespace beijing_clock
