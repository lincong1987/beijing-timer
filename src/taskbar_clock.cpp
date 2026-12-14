#include "taskbar_clock.h"

#include <objbase.h>
#include <oleauto.h>
#include <shellapi.h>
#include <uiautomation.h>
#include <winreg.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace beijing_clock {
namespace {

template <typename T>
struct ComPtr {
    T* ptr{};

    ComPtr() = default;
    ~ComPtr() { reset(); }
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    void reset(T* next = nullptr) {
        if (ptr) ptr->Release();
        ptr = next;
    }

    T** out() {
        reset();
        return &ptr;
    }

    T* operator->() const { return ptr; }
    explicit operator bool() const { return ptr != nullptr; }
};

struct ScopedBstr {
    BSTR value{};
    explicit ScopedBstr(const wchar_t* text) : value(SysAllocString(text)) {}
    ~ScopedBstr() {
        if (value) SysFreeString(value);
    }
    ScopedBstr(const ScopedBstr&) = delete;
    ScopedBstr& operator=(const ScopedBstr&) = delete;
};

PixelRect to_pixel_rect(const RECT& r) {
    return {static_cast<int>(r.left), static_cast<int>(r.top),
            static_cast<int>(r.right), static_cast<int>(r.bottom)};
}

bool has_digit_or_colon(const wchar_t* text) {
    if (!text) return false;
    for (const wchar_t* p = text; *p; ++p) {
        if (*p == L':' || (*p >= L'0' && *p <= L'9')) return true;
    }
    return false;
}

int clamp_byte(int v) {
    return std::clamp(v, 0, 255);
}

int perceived_luminance(COLORREF color) {
    const int r = GetRValue(color);
    const int g = GetGValue(color);
    const int b = GetBValue(color);
    return (299 * r + 587 * g + 114 * b) / 1000;
}

bool is_shell_background_class(const wchar_t* class_name) {
    return std::wcscmp(class_name, L"Progman") == 0 ||
           std::wcscmp(class_name, L"WorkerW") == 0 ||
           std::wcscmp(class_name, L"Shell_TrayWnd") == 0 ||
           std::wcscmp(class_name, L"Shell_SecondaryTrayWnd") == 0 ||
           std::wcscmp(class_name, L"Windows.UI.Core.CoreWindow") == 0;
}

} // namespace

TaskbarClockLocator::~TaskbarClockLocator() {
    if (uia_) {
        uia_->Release();
        uia_ = nullptr;
    }
}

bool TaskbarClockLocator::ensure_uia() {
    if (uia_) return true;
    const HRESULT hr = CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                        IID_IUIAutomation, reinterpret_cast<void**>(&uia_));
    if (FAILED(hr) || !uia_) {
        uia_ = nullptr;
        return false;
    }
    return true;
}

bool TaskbarClockLocator::locate_win11_clock(HWND tray, PixelRect tray_rect, PixelRect& out_rect) {
    if (!ensure_uia()) return false;

    ComPtr<IUIAutomationElement> tray_el;
    if (FAILED(uia_->ElementFromHandle(tray, tray_el.out())) || !tray_el) return false;

    ScopedBstr class_name(L"SystemTray.OmniButton");
    if (!class_name.value) return false;

    VARIANT prop{};
    VariantInit(&prop);
    prop.vt = VT_BSTR;
    prop.bstrVal = class_name.value;

    ComPtr<IUIAutomationCondition> cond;
    const HRESULT cond_hr = uia_->CreatePropertyCondition(UIA_ClassNamePropertyId, prop, cond.out());
    if (FAILED(cond_hr) || !cond) return false;

    ComPtr<IUIAutomationElementArray> elements;
    if (FAILED(tray_el->FindAll(TreeScope_Descendants, cond.ptr, elements.out())) || !elements) return false;

    int count = 0;
    if (FAILED(elements->get_Length(&count)) || count <= 0) return false;

    bool found = false;
    bool best_has_time_text = false;
    int best_right = -1;
    PixelRect best_rect{};

    for (int i = 0; i < count; ++i) {
        ComPtr<IUIAutomationElement> el;
        if (FAILED(elements->GetElement(i, el.out())) || !el) continue;

        RECT raw{};
        if (FAILED(el->get_CurrentBoundingRectangle(&raw))) continue;
        const PixelRect candidate = compute_taskbar_overlay_rect(to_pixel_rect(raw), tray_rect);
        if (candidate.right <= candidate.left || candidate.bottom <= candidate.top) continue;
        if ((candidate.right - candidate.left) < 24 || (candidate.bottom - candidate.top) < 16) continue;

        bool time_text = false;
        BSTR name{};
        if (SUCCEEDED(el->get_CurrentName(&name)) && name) {
            time_text = has_digit_or_colon(name);
            SysFreeString(name);
        }

        if (!found || (time_text && !best_has_time_text) ||
            (time_text == best_has_time_text && candidate.right > best_right)) {
            found = true;
            best_has_time_text = time_text;
            best_right = candidate.right;
            best_rect = candidate;
        }
    }

    if (!found) return false;
    out_rect = best_rect;
    return true;
}

TaskbarClockInfo TaskbarClockLocator::locate(UINT fallback_dpi) {
    TaskbarClockInfo info{};
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray || !IsWindowVisible(tray)) return info;
    info.taskbar_hwnd = tray;

    RECT raw_tray{};
    if (!GetWindowRect(tray, &raw_tray)) return info;
    info.taskbar_rect = to_pixel_rect(raw_tray);

    HMONITOR monitor = MonitorFromWindow(tray, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mon_info{sizeof(mon_info)};
    if (!GetMonitorInfoW(monitor, &mon_info)) return info;

    info.taskbar_visible = is_taskbar_rect_visible(info.taskbar_rect, to_pixel_rect(mon_info.rcMonitor));
    if (!info.taskbar_visible) return info;

    // Tier 1: Classic / Windows 10 TrayClockWClass.
    if (HWND notify = FindWindowExW(tray, nullptr, L"TrayNotifyWnd", nullptr)) {
        if (HWND classic_clock = FindWindowExW(notify, nullptr, L"TrayClockWClass", nullptr)) {
            RECT raw_clock{};
            if (IsWindowVisible(classic_clock) && GetWindowRect(classic_clock, &raw_clock)) {
                const PixelRect overlay = compute_taskbar_overlay_rect(to_pixel_rect(raw_clock), info.taskbar_rect);
                if (overlay.right > overlay.left && overlay.bottom > overlay.top) {
                    info.found = true;
                    info.clock_rect = overlay;
                    return info;
                }
            }
        }
    }

    // Tier 2: Windows 11 XAML taskbar clock via UI Automation.
    PixelRect win11_rect{};
    if (locate_win11_clock(tray, info.taskbar_rect, win11_rect)) {
        info.found = true;
        info.clock_rect = win11_rect;
        return info;
    }

    // Tier 3: Conservative horizontal taskbar fallback near the right edge.
    const int tray_w = info.taskbar_rect.right - info.taskbar_rect.left;
    const int tray_h = info.taskbar_rect.bottom - info.taskbar_rect.top;
    if (tray_w > tray_h) {
        const UINT dpi = fallback_dpi ? fallback_dpi : 96;
        const int right = info.taskbar_rect.right - scale_design_px(12, dpi);
        const int left = right - scale_design_px(72, dpi);
        const PixelRect estimated{left, info.taskbar_rect.top, right, info.taskbar_rect.bottom};
        const PixelRect overlay = compute_taskbar_overlay_rect(estimated, info.taskbar_rect);
        if (overlay.right > overlay.left && overlay.bottom > overlay.top) {
            info.found = true;
            info.clock_rect = overlay;
        }
    }
    return info;
}

bool is_system_taskbar_light() {
    HKEY key{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
        return false;
    }
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = 0;
    const LONG result = RegQueryValueExW(key, L"SystemUsesLightTheme", nullptr, &type,
                                         reinterpret_cast<LPBYTE>(&value), &size);
    RegCloseKey(key);
    return result == ERROR_SUCCESS && type == REG_DWORD && value != 0;
}

TaskbarAppearance sample_taskbar_appearance(const TaskbarClockInfo& info) {
    TaskbarAppearance appearance{};
    appearance.is_light = is_system_taskbar_light();
    appearance.bg = appearance.is_light ? RGB(243, 243, 243) : RGB(28, 28, 28);
    appearance.text = appearance.is_light ? RGB(24, 24, 24) : RGB(255, 255, 255);

    if (info.found && info.taskbar_visible) {
        HDC screen_dc = GetDC(nullptr);
        if (screen_dc) {
            const int ys[2] = {
                std::min(info.taskbar_rect.bottom - 3, info.taskbar_rect.top + 6),
                std::max(info.taskbar_rect.top + 6, info.taskbar_rect.bottom - 5),
            };
            const int xs[3] = {
                info.clock_rect.left - 5,
                info.clock_rect.left - 3,
                info.clock_rect.right + 2,
            };

            long long sum_r = 0;
            long long sum_g = 0;
            long long sum_b = 0;
            int valid_count = 0;

            for (int y : ys) {
                if (y <= info.taskbar_rect.top || y >= info.taskbar_rect.bottom) continue;
                for (int idx = 0; idx < 3; ++idx) {
                    const int x = xs[idx];
                    if (idx < 2 && x <= info.taskbar_rect.left + 2) continue;
                    if (idx == 2 && x >= info.taskbar_rect.right - 2) continue;
                    const COLORREF sample = GetPixel(screen_dc, x, y);
                    if (sample == CLR_INVALID) continue;
                    const int lum = perceived_luminance(sample);
                    if ((!appearance.is_light && lum < 140) || (appearance.is_light && lum >= 115)) {
                        sum_r += GetRValue(sample);
                        sum_g += GetGValue(sample);
                        sum_b += GetBValue(sample);
                        ++valid_count;
                    }
                }
            }
            ReleaseDC(nullptr, screen_dc);

            if (valid_count > 0) {
                appearance.bg = RGB(static_cast<BYTE>(sum_r / valid_count),
                                    static_cast<BYTE>(sum_g / valid_count),
                                    static_cast<BYTE>(sum_b / valid_count));
            }
        }
    }

    const int delta = appearance.is_light ? -16 : 18;
    appearance.hover_bg = RGB(clamp_byte(GetRValue(appearance.bg) + delta),
                              clamp_byte(GetGValue(appearance.bg) + delta),
                              clamp_byte(GetBValue(appearance.bg) + delta));
    return appearance;
}

bool is_fullscreen_active_on_monitor(HWND tray_hwnd, HWND clock_hwnd, HWND calendar_hwnd) {
    if (!tray_hwnd) return false;

    QUERY_USER_NOTIFICATION_STATE state{};
    if (SUCCEEDED(SHQueryUserNotificationState(&state))) {
        if (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE) {
            return true;
        }
    }

    HWND fg = GetForegroundWindow();
    if (!fg || fg == tray_hwnd || fg == clock_hwnd || fg == calendar_hwnd) return false;
    if (!IsWindowVisible(fg) || IsIconic(fg)) return false;

    wchar_t class_name[128]{};
    if (GetClassNameW(fg, class_name, static_cast<int>(std::size(class_name))) > 0) {
        if (is_shell_background_class(class_name)) return false;
    }

    HMONITOR tray_mon = MonitorFromWindow(tray_hwnd, MONITOR_DEFAULTTONEAREST);
    HMONITOR fg_mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    if (!tray_mon || tray_mon != fg_mon) return false;

    MONITORINFO mon_info{sizeof(mon_info)};
    if (!GetMonitorInfoW(tray_mon, &mon_info)) return false;

    RECT fg_rect{};
    if (!GetWindowRect(fg, &fg_rect)) return false;

    return is_rect_covering_monitor(to_pixel_rect(fg_rect), to_pixel_rect(mon_info.rcMonitor));
}

bool is_window_above(HWND upper, HWND lower) {
    if (!upper || !lower || upper == lower) return false;
    HWND cursor = upper;
    for (int step = 0; step < 500; ++step) {
        cursor = GetWindow(cursor, GW_HWNDNEXT);
        if (!cursor) return false;
        if (cursor == lower) return true;
    }
    return false;
}

void open_windows_notification_center() {
    INPUT inputs[4]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_LWIN;

    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = 'N';

    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = 'N';
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;

    inputs[3].type = INPUT_KEYBOARD;
    inputs[3].ki.wVk = VK_LWIN;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;

    SendInput(4, inputs, sizeof(INPUT));
}

} // namespace beijing_clock
