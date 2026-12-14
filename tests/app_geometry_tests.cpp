#include "app_geometry.h"

#include <cstdlib>
#include <iostream>

using namespace beijing_clock;

namespace {
int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        ++failures;
    }
}
}

int main() {
    const PixelRect work{0, 0, 1920, 1080};
    expect(!detect_edge_contact({700, 300, 860, 362}, work).any(), "centered window does not contact an edge");
    expect(detect_edge_contact({0, 300, 160, 362}, work).left, "left edge contact detected");
    expect(detect_edge_contact({1760, 300, 1920, 362}, work).right, "right edge contact detected");
    expect(detect_edge_contact({700, 0, 860, 62}, work).top, "top edge contact detected");
    expect(detect_edge_contact({700, 1018, 860, 1080}, work).bottom, "bottom edge contact detected");

    const auto corner = detect_edge_contact({0, 0, 160, 62}, work);
    expect(corner.left && corner.top, "corner contact detects both edges");
    const auto snapped = snap_to_contact({40, 50, 200, 112}, work, corner);
    expect(snapped.left == 0 && snapped.top == 0 && snapped.right == 160 && snapped.bottom == 62,
           "snap moves only contacting edges");

    const auto clamped = clamp_rect_to_work_area({-500, 1200, -340, 1262}, work);
    expect(clamped.left == 0 && clamped.top == 1018 && clamped.right == 160 && clamped.bottom == 1080,
           "clamp keeps the complete widget reachable");
    expect(scale_design_px(16, 96) == 16 && scale_design_px(16, 120) == 20 &&
           scale_design_px(16, 144) == 24 && scale_design_px(16, 192) == 32,
           "DPI scaling uses 96 DPI design coordinates");
    expect(unscale_pixel(24, 144) == 16, "DPI inverse scaling returns design coordinates");

    const PixelRect taskbar{0, 2088, 3840, 2160};
    const PixelRect overlay = compute_taskbar_overlay_rect({3711, 2088, 3816, 2160}, taskbar);
    expect(overlay.left == 3711 && overlay.top == 2089 && overlay.right == 3816 && overlay.bottom == 2160,
           "taskbar overlay preserves 1px top hairline");
    const PixelRect clamped_overlay = compute_taskbar_overlay_rect({3700, 2080, 3900, 2170}, taskbar);
    expect(clamped_overlay.left == 3700 && clamped_overlay.top == 2089 && clamped_overlay.right == 3840 && clamped_overlay.bottom == 2160,
           "taskbar overlay clamps to taskbar bounds");
    const PixelRect invalid_overlay = compute_taskbar_overlay_rect({0, 0, 10, 10}, taskbar);
    expect(invalid_overlay.right == 0 && invalid_overlay.bottom == 0,
           "tiny or non-intersecting overlay rect returns empty");

    const PixelRect monitor{0, 0, 3840, 2160};
    expect(is_taskbar_rect_visible(taskbar, monitor), "normal taskbar is visible");
    expect(!is_taskbar_rect_visible({0, 2158, 3840, 2162}, monitor), "auto-hidden 2px taskbar sliver is hidden");
    expect(is_rect_covering_monitor({0, 0, 3840, 2160}, monitor), "exact monitor rect counts as fullscreen");
    expect(!is_rect_covering_monitor({0, 0, 3840, 2088}, monitor), "maximized window above taskbar is not fullscreen");

    const PixelRect overlay_work{0, 0, 3840, 2088};
    const PixelRect popup_overlay = compute_calendar_popup_rect(overlay, overlay_work, 400, 540, 12, true, 0);
    expect(popup_overlay.left == 3428 && popup_overlay.top == 1536 && popup_overlay.right == 3828 && popup_overlay.bottom == 2076,
           "calendar popup in overlay mode aligns to bottom-right work area");
    const PixelRect popup_left = compute_calendar_popup_rect({0, 400, 26, 472}, work, 400, 540, 8, false, 1);
    expect(popup_left.left == 34 && popup_left.right == 434, "left-docked popup opens to the right of card");

    const PixelRect cal_br = compute_calendar_popup_rect(overlay, overlay_work, 600, 810, 18, true, 0);
    const PixelRect set_br = resize_popup_preserving_bounds(cal_br, overlay_work, 690, 957, 18);
    expect(set_br.right <= overlay_work.right - 18 && set_br.bottom <= overlay_work.bottom - 18 &&
           set_br.left >= overlay_work.left && set_br.top >= overlay_work.top &&
           (set_br.right - set_br.left) == 690 && (set_br.bottom - set_br.top) == 957,
           "resized settings popup anchors bottom-right without overflowing work area");
    const PixelRect cal_back = resize_popup_preserving_bounds(set_br, overlay_work, 600, 810, 18);
    expect(cal_back.right == set_br.right && cal_back.bottom == set_br.bottom,
           "returning to calendar keeps bottom-right anchor aligned");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "All app geometry tests passed.\n";
    return EXIT_SUCCESS;
}
