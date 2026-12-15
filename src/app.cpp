#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objbase.h>
#include <uxtheme.h>
#include <winreg.h>

#include "app_geometry.h"
#include "calendar_core.h"
#include "icons.h"
#include "lunar_calendar.h"
#include "resource.h"
#include "taskbar_clock.h"
#include "ui_motion.h"
#include "version.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

using namespace beijing_clock;

namespace {
constexpr wchar_t kClockClass[] = L"BeijingClock.Widget";
constexpr wchar_t kCalendarClass[] = L"BeijingClock.Calendar";
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT_PTR kTrayId = 1;
constexpr int kClockHeight = 62;
constexpr int kClockCollapsedWidth = 26;
constexpr int kClockCollapsedHeight = 72;
constexpr int kCollapsedProtrusion = 8;
constexpr int kTopTabWidth = 64;
constexpr int kTopTabHeight = 24;
constexpr int kCalendarWidth = 400;
constexpr int kCalendarHeight = 540;
constexpr int kSettingsWidth = 460;
constexpr int kSettingsHeight = 676;
constexpr COLORREF kBackground = RGB(38, 38, 38);
constexpr COLORREF kMuted = RGB(145, 145, 145);
constexpr COLORREF kAccent = RGB(72, 190, 240);
constexpr COLORREF kClockBackground = RGB(35, 48, 37);
constexpr COLORREF kClockBorder = RGB(70, 86, 72);

struct Palette {
    COLORREF background;
    COLORREF text;
    COLORREF secondary;
    COLORREF muted;
    COLORREF accent;
    COLORREF accent_text;
    COLORREF button_bg;
    COLORREF button_edge;
    COLORREF divider;
    COLORREF clock_bg;
    COLORREF clock_border;
    COLORREF clock_text;
    COLORREF clock_sub;
    COLORREF pill_on_bg;
    COLORREF pill_on_edge;
    COLORREF pill_off_bg;
    COLORREF pill_off_edge;
    COLORREF pill_text;
    COLORREF toggle_off;
    COLORREF festival_statutory;
    COLORREF festival_other;
    COLORREF today_outline;
    COLORREF adjacent_sub;
    COLORREF card_bg;
    COLORREF card_edge;
    COLORREF input_bg;
    COLORREF input_edge;
    COLORREF hover_bg;
    COLORREF accent_hover;
};

enum class DockSide { None, Left, Right, Top };
enum class CalendarMode { Days, Months, Years };
enum class Theme { Dark, Light };
enum class WeekdayMode { Off, Long, Short };
enum class TaskbarClickAction { Calendar, SystemNotification };
enum class Label {
    Calendar, Settings, DateFormat, TimeFormat, Language, FontFamily, FontSize,
    DateFont, TimeFont, WeekStart, AdjacentDays, WeekNumbers, FormatHint,
    Save, Back, Open, Exit, EmptyFormat, Chinese, English,
    Lunar, Holidays, AdjacentShort, WeekShort, LunarShort, FestShort,
    ThemeMode, ThemeDark, ThemeLight, ClockWeekday, WeekdayOff, WeekdayLong, WeekdayShort, ShowSeconds, AutoStart,
    CoverSystemClock, SyncSettingsFormat, OpenNotificationCenter,
    ClickClockAction, ActionBeijingCalendar, ActionSystemPanel,
    SectionFormat, SectionAppearance, SectionSystem
};

struct AppSettings {
    std::string date_format{"yyyy-MM-dd"};
    std::string time_format{"HH:mm:ss"};
    std::string date_font{"Microsoft YaHei UI"};
    std::string time_font{"Microsoft YaHei UI"};
    int date_font_size{15};
    int time_font_size{16};
    Theme theme{Theme::Dark};
    WeekdayMode weekday{WeekdayMode::Long};
    bool show_seconds{true};
    bool autostart{false};
    bool cover_system_clock{true};
    bool taskbar_sync_format{true};
    TaskbarClickAction taskbar_click_action{TaskbarClickAction::Calendar};
    CalendarSettings calendar{1, true, false, Language::Chinese, true, true};
    int clock_x{-1};
    int clock_y{-1};
    DockSide dock{DockSide::None};
};

HINSTANCE g_instance{};
HWND g_clock{};
HWND g_calendar{};
HWND g_date_edit{};
HWND g_time_edit{};
HWND g_week_combo{};
HWND g_date_font_combo{};
HWND g_date_size_combo{};
HWND g_time_font_combo{};
HWND g_time_size_combo{};
HFONT g_control_font{};
HBRUSH g_input_brush{};
HICON g_tray_icon{};
HANDLE g_mutex{};
NOTIFYICONDATAW g_tray{};
AppSettings g_settings;

struct SettingsDraft {
    Language language{Language::Chinese};
    Theme theme{Theme::Dark};
    WeekdayMode weekday{WeekdayMode::Long};
    bool cover_system_clock{true};
    bool taskbar_sync_format{true};
    TaskbarClickAction taskbar_click_action{TaskbarClickAction::Calendar};
    bool show_seconds{true};
    bool autostart{false};
    bool show_lunar{true};
    bool show_holidays{true};
    bool show_adjacent_days{true};
    bool show_week_numbers{false};
};

SettingsDraft g_draft{};
Theme g_saved_theme{Theme::Dark};
Language g_saved_language{Language::Chinese};
bool g_calendar_tracking_mouse{false};

constexpr UINT_PTR kMotionTimer = 4;
constexpr int kCellId = 70;
constexpr int kFooterId = 40;
enum CalendarHit { Close = 1, Settings, Year, Month, Previous, Next, FooterSettings };

struct CalendarMotion {
    int hover_id{};
    std::array<Transition, kCellId + 42> highlights{};
    std::array<Transition, 8> switches{};
    Transition language, theme, weekday, click_action;
    Transition opening, page, selection;
    int direction{};

    float hover(MotionFrame& frame, int id) {
        return highlights[id].sample(frame, hover_id == id ? 1.0f : 0.0f, 130);
    }
};

CalendarMotion g_ui;
Transition g_clock_highlight;

bool animations_enabled() {
    BOOL enabled = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0);
    return enabled != FALSE;
}

bool g_animations_enabled = animations_enabled();

struct MotionTimer {
    bool armed{};

    void update(HWND hwnd, bool running) {
        const bool needed = running && IsWindowVisible(hwnd);
        if (needed == armed) return;
        if (needed) armed = SetTimer(hwnd, kMotionTimer, 16, nullptr) != 0;
        else {
            KillTimer(hwnd, kMotionTimer);
            armed = false;
        }
    }
};

MotionTimer g_calendar_timer, g_clock_timer;

COLORREF mix(COLORREF a, COLORREF b, float t) {
    const auto channel = [t](int x, int y) { return std::lround(x + (y - x) * t); };
    return RGB(channel(GetRValue(a), GetRValue(b)), channel(GetGValue(a), GetGValue(b)),
               channel(GetBValue(a), GetBValue(b)));
}

const Palette& palette() {
    static constexpr Palette dark{
        RGB(34, 35, 39), RGB(245, 245, 247), RGB(222, 224, 230), RGB(148, 152, 162),
        RGB(72, 190, 240), RGB(18, 24, 28), RGB(54, 56, 62), RGB(76, 78, 86), RGB(62, 64, 72),
        RGB(35, 48, 37), RGB(70, 86, 72), RGB(255, 255, 255), RGB(200, 215, 205),
        RGB(39, 55, 66), RGB(58, 91, 108), RGB(48, 50, 56), RGB(72, 74, 82), RGB(225, 225, 225),
        RGB(88, 90, 98), RGB(240, 82, 82), RGB(255, 170, 90), RGB(72, 190, 240), RGB(96, 96, 96),
        RGB(44, 46, 51), RGB(64, 66, 74), RGB(32, 33, 37), RGB(76, 78, 88),
        RGB(58, 60, 68), RGB(96, 204, 248),
    };
    static constexpr Palette light{
        RGB(246, 247, 250), RGB(24, 26, 30), RGB(62, 66, 74), RGB(126, 130, 142),
        RGB(24, 132, 210), RGB(255, 255, 255), RGB(234, 236, 242), RGB(208, 212, 220), RGB(214, 218, 226),
        RGB(245, 247, 246), RGB(200, 210, 204), RGB(24, 28, 26), RGB(64, 82, 70),
        RGB(226, 240, 253), RGB(166, 205, 239), RGB(234, 236, 242), RGB(208, 212, 220), RGB(40, 40, 46),
        RGB(178, 182, 192), RGB(214, 64, 64), RGB(212, 126, 48), RGB(24, 132, 210), RGB(160, 160, 170),
        RGB(255, 255, 255), RGB(220, 224, 232), RGB(247, 248, 251), RGB(196, 202, 212),
        RGB(238, 240, 246), RGB(36, 148, 224),
    };
    return g_settings.theme == Theme::Light ? light : dark;
}

bool is_light_theme() { return g_settings.theme == Theme::Light; }

Date g_selected_date{};
int g_view_year{};
unsigned g_view_month{};
UINT g_clock_dpi{96};
UINT g_calendar_dpi{96};
UINT g_taskbar_created{};
bool g_settings_view{};
bool g_suppress_calendar_deactivate{};
bool g_calendar_dragging{};
bool g_calendar_moved{};
POINT g_calendar_drag_start{};
POINT g_calendar_window_start{};
CalendarMode g_calendar_mode{CalendarMode::Days};
RECT g_year_hit{};
RECT g_month_hit{};
bool g_dragging{};
bool g_moved{};
bool g_expanded{true};
bool g_tracking_mouse{};
bool g_clock_hovered{};
bool g_overlay_hidden{};
POINT g_drag_start{};
POINT g_window_start{};
std::wstring g_config_path;
TaskbarClockLocator g_locator;
TaskbarClockInfo g_taskbar_info{};
TaskbarAppearance g_taskbar_appearance{};
HWINEVENTHOOK g_fg_hook{};
unsigned g_overlay_tick{};

int scale(int value, UINT dpi) { return scale_design_px(value, dpi); }
int unscale(int value, UINT dpi) { return unscale_pixel(value, dpi); }
UINT current_dpi(HWND hwnd) {
    const UINT dpi = hwnd ? GetDpiForWindow(hwnd) : GetDpiForSystem();
    return dpi ? dpi : 96;
}

bool is_chinese() { return g_settings.calendar.language == Language::Chinese; }

std::wstring utf8_to_wide(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (size <= 1) return {};
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, result.data(), size);
    result.resize(static_cast<std::size_t>(size - 1));
    return result;
}

std::string wide_to_utf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, result.data(), size, nullptr, nullptr);
    result.resize(static_cast<std::size_t>(size - 1));
    return result;
}

std::wstring label(Label item) {
    const bool zh = is_chinese();
    switch (item) {
    case Label::Calendar: return zh ? L"日历" : L"Calendar";
    case Label::Settings: return zh ? L"设置" : L"Settings";
    case Label::DateFormat: return zh ? L"日期格式" : L"Date format";
    case Label::TimeFormat: return zh ? L"时间格式" : L"Time format";
    case Label::Language: return zh ? L"语言 / Language" : L"Language / 语言";
    case Label::FontFamily: return zh ? L"字体" : L"Font family";
    case Label::FontSize: return zh ? L"字号" : L"Size";
    case Label::DateFont: return zh ? L"日期字体" : L"Date font";
    case Label::TimeFont: return zh ? L"时间字体" : L"Time font";
    case Label::WeekStart: return zh ? L"星期起始日" : L"Week starts on";
    case Label::AdjacentDays: return zh ? L"显示相邻月份日期" : L"Show adjacent month days";
    case Label::WeekNumbers: return zh ? L"显示 ISO 周数" : L"Show ISO week numbers";
    case Label::Lunar: return zh ? L"显示农历" : L"Show lunar calendar";
    case Label::Holidays: return zh ? L"显示节假日" : L"Show holidays";
    case Label::AdjacentShort: return zh ? L"相邻" : L"Adj";
    case Label::WeekShort: return zh ? L"周数" : L"Week";
    case Label::LunarShort: return zh ? L"农历" : L"Lunar";
    case Label::FestShort: return zh ? L"节日" : L"Fest";
    case Label::FormatHint: return zh ? L"格式：yyyy 年，MM 月，dd 日；HH 时，mm 分，ss 秒" : L"Tokens: yyyy year, MM month, dd day; HH:mm:ss time";
    case Label::Save: return zh ? L"保存设置" : L"Save settings";
    case Label::Back: return zh ? L"返回日历" : L"Back to calendar";
    case Label::Open: return zh ? L"打开日历和设置" : L"Open calendar and settings";
    case Label::Exit: return zh ? L"退出北京时间" : L"Exit Beijing Clock";
    case Label::EmptyFormat: return zh ? L"日期和时间格式不能为空。" : L"Date and time formats cannot be empty.";
    case Label::Chinese: return L"简体中文";
    case Label::English: return L"English";
    case Label::ThemeMode: return zh ? L"主题" : L"Theme";
    case Label::ThemeDark: return zh ? L"深色" : L"Dark";
    case Label::ThemeLight: return zh ? L"浅色" : L"Light";
    case Label::ClockWeekday: return zh ? L"小卡片显示星期" : L"Weekday on card";
    case Label::WeekdayOff: return zh ? L"不显示" : L"Off";
    case Label::WeekdayLong: return zh ? L"完整（星期一）" : L"Full (Monday)";
    case Label::WeekdayShort: return zh ? L"简短（周一）" : L"Short (Mon)";
    case Label::ShowSeconds: return zh ? L"时间显示秒" : L"Show seconds";
    case Label::AutoStart: return zh ? L"开机自动启动" : L"Start with Windows";
    case Label::CoverSystemClock: return zh ? L"覆盖系统时间" : L"Cover system clock";
    case Label::SyncSettingsFormat: return zh ? L"同步设置格式" : L"Sync settings format";
    case Label::OpenNotificationCenter: return zh ? L"打开系统通知中心" : L"Open Notification Center";
    case Label::ClickClockAction: return zh ? L"点击时间打开" : L"Clock click opens";
    case Label::ActionBeijingCalendar: return zh ? L"北京时间日历" : L"Beijing Calendar";
    case Label::ActionSystemPanel: return zh ? L"系统通知中心" : L"Notification Center";
    case Label::SectionFormat: return zh ? L"格式与字体" : L"Format & Typography";
    case Label::SectionAppearance: return zh ? L"外观与日历" : L"Appearance & Calendar";
    case Label::SectionSystem: return zh ? L"显示与系统开关" : L"Display & System";
    }
    return {};
}

std::wstring config_file_path() {
    wchar_t app_data[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, app_data))) return L"settings.ini";
    std::wstring directory = app_data;
    directory += L"\\BeijingClock";
    CreateDirectoryW(directory.c_str(), nullptr);
    return directory + L"\\settings.ini";
}

constexpr wchar_t kRunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValueName[] = L"BeijingClock";

std::wstring executable_path() {
    std::wstring buffer(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) return {};
        if (length < buffer.size() - 1) {
            buffer.resize(length);
            return buffer;
        }
        buffer.resize(buffer.size() * 2);
    }
}

bool query_autostart_registry() {
    HKEY key{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    const bool present = RegQueryValueExW(key, kRunValueName, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    RegCloseKey(key);
    return present;
}

bool apply_autostart_registry(bool enabled) {
    HKEY key{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    bool ok = true;
    if (enabled) {
        std::wstring command = L"\"" + executable_path() + L"\"";
        ok = RegSetValueExW(key, kRunValueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()),
                            static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    } else {
        const LONG result = RegDeleteValueW(key, kRunValueName);
        ok = result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND;
    }
    RegCloseKey(key);
    return ok;
}

std::wstring read_profile_string(const wchar_t* key, const wchar_t* fallback) {
    wchar_t buffer[256]{};
    GetPrivateProfileStringW(L"Settings", key, fallback, buffer, static_cast<DWORD>(std::size(buffer)), g_config_path.c_str());
    return buffer;
}

void write_profile_int(const wchar_t* key, int value) {
    wchar_t buffer[24]{};
    _snwprintf_s(buffer, std::size(buffer), _TRUNCATE, L"%d", value);
    WritePrivateProfileStringW(L"Settings", key, buffer, g_config_path.c_str());
}

void save_settings();

void load_settings() {
    g_config_path = config_file_path();
    g_settings.date_format = wide_to_utf8(read_profile_string(L"DateFormat", L"yyyy-MM-dd"));
    g_settings.time_format = wide_to_utf8(read_profile_string(L"TimeFormat", L"HH:mm:ss"));
    g_settings.date_font = wide_to_utf8(read_profile_string(L"DateFont", L"Microsoft YaHei UI"));
    g_settings.time_font = wide_to_utf8(read_profile_string(L"TimeFont", L"Microsoft YaHei UI"));
    g_settings.date_font_size = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Settings", L"DateFontSize", 15, g_config_path.c_str())), 9, 36);
    g_settings.time_font_size = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Settings", L"TimeFontSize", 16, g_config_path.c_str())), 9, 36);
    g_settings.show_seconds = GetPrivateProfileIntW(L"Settings", L"ShowSeconds", 1, g_config_path.c_str()) != 0;
    g_settings.autostart = query_autostart_registry();
    g_settings.cover_system_clock = GetPrivateProfileIntW(L"Settings", L"CoverSystemClock", 1, g_config_path.c_str()) != 0;
    g_settings.taskbar_sync_format = GetPrivateProfileIntW(L"Settings", L"TaskbarSyncFormat", 1, g_config_path.c_str()) != 0;
    const auto click_action = read_profile_string(L"TaskbarClickAction", L"calendar");
    g_settings.taskbar_click_action = click_action == L"system"
        ? TaskbarClickAction::SystemNotification
        : TaskbarClickAction::Calendar;
    const auto theme = read_profile_string(L"Theme", L"dark");
    g_settings.theme = theme == L"light" ? Theme::Light : Theme::Dark;
    const auto weekday_mode = read_profile_string(L"ClockWeekday", L"long");
    if (weekday_mode == L"off") g_settings.weekday = WeekdayMode::Off;
    else if (weekday_mode == L"short") g_settings.weekday = WeekdayMode::Short;
    else g_settings.weekday = WeekdayMode::Long;
    g_settings.calendar.week_start = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Settings", L"WeekStart", 1, g_config_path.c_str())), 0, 6);
    g_settings.calendar.show_adjacent_days = GetPrivateProfileIntW(L"Settings", L"AdjacentDays", 1, g_config_path.c_str()) != 0;
    g_settings.calendar.show_week_numbers = GetPrivateProfileIntW(L"Settings", L"WeekNumbers", 0, g_config_path.c_str()) != 0;
    g_settings.calendar.show_lunar = GetPrivateProfileIntW(L"Settings", L"ShowLunar", 1, g_config_path.c_str()) != 0;
    g_settings.calendar.show_holidays = GetPrivateProfileIntW(L"Settings", L"ShowHolidays", 1, g_config_path.c_str()) != 0;
    const auto language = read_profile_string(L"Language", L"zh");
    g_settings.calendar.language = language == L"en" ? Language::English : Language::Chinese;
    g_settings.clock_x = GetPrivateProfileIntW(L"Settings", L"ClockX", -1, g_config_path.c_str());
    g_settings.clock_y = GetPrivateProfileIntW(L"Settings", L"ClockY", -1, g_config_path.c_str());
    const auto dock = read_profile_string(L"Dock", L"");
    if (dock == L"left") g_settings.dock = DockSide::Left;
    else if (dock == L"right") g_settings.dock = DockSide::Right;
    else if (dock == L"top") g_settings.dock = DockSide::Top;
}

void save_settings() {
    WritePrivateProfileStringW(L"Settings", L"DateFormat", utf8_to_wide(g_settings.date_format).c_str(), g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"TimeFormat", utf8_to_wide(g_settings.time_format).c_str(), g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"DateFont", utf8_to_wide(g_settings.date_font).c_str(), g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"TimeFont", utf8_to_wide(g_settings.time_font).c_str(), g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"Language", is_chinese() ? L"zh" : L"en", g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"Dock", g_settings.dock == DockSide::Left ? L"left" : g_settings.dock == DockSide::Right ? L"right" : g_settings.dock == DockSide::Top ? L"top" : L"none", g_config_path.c_str());
    write_profile_int(L"DateFontSize", g_settings.date_font_size);
    write_profile_int(L"TimeFontSize", g_settings.time_font_size);
    write_profile_int(L"ShowSeconds", g_settings.show_seconds ? 1 : 0);
    write_profile_int(L"CoverSystemClock", g_settings.cover_system_clock ? 1 : 0);
    write_profile_int(L"TaskbarSyncFormat", g_settings.taskbar_sync_format ? 1 : 0);
    WritePrivateProfileStringW(L"Settings", L"TaskbarClickAction",
        g_settings.taskbar_click_action == TaskbarClickAction::SystemNotification ? L"system" : L"calendar",
        g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"Theme", is_light_theme() ? L"light" : L"dark", g_config_path.c_str());
    WritePrivateProfileStringW(L"Settings", L"ClockWeekday",
        g_settings.weekday == WeekdayMode::Off ? L"off" : g_settings.weekday == WeekdayMode::Short ? L"short" : L"long",
        g_config_path.c_str());
    write_profile_int(L"WeekStart", g_settings.calendar.week_start);
    write_profile_int(L"AdjacentDays", g_settings.calendar.show_adjacent_days ? 1 : 0);
    write_profile_int(L"WeekNumbers", g_settings.calendar.show_week_numbers ? 1 : 0);
    write_profile_int(L"ShowLunar", g_settings.calendar.show_lunar ? 1 : 0);
    write_profile_int(L"ShowHolidays", g_settings.calendar.show_holidays ? 1 : 0);
    write_profile_int(L"ClockX", g_settings.clock_x);
    write_profile_int(L"ClockY", g_settings.clock_y);
}

std::wstring clock_line(bool date_line) {
    const auto now = beijing_now();
    if (date_line) {
        std::wstring text = utf8_to_wide(format_date(now.date, g_settings.date_format));
        if (g_settings.weekday != WeekdayMode::Off) {
            if (!text.empty()) text += L" ";
            if (is_chinese()) {
                if (g_settings.weekday == WeekdayMode::Long) text += utf8_to_wide(localized_weekday_name(weekday(now.date), Language::Chinese, false));
                else {
                    std::wstring short_name = utf8_to_wide(localized_weekday_name(weekday(now.date), Language::Chinese, true));
                    text += L"周" + short_name;
                }
            } else {
                text += utf8_to_wide(localized_weekday_name(weekday(now.date), Language::English,
                                                            g_settings.weekday == WeekdayMode::Short));
            }
        }
        return text;
    }
    return utf8_to_wide(format_time(now, g_settings.time_format, g_settings.show_seconds));
}

void set_dc_layout(HDC dc, UINT dpi) {
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, 96, 96, nullptr);
    SetViewportExtEx(dc, static_cast<int>(dpi), static_cast<int>(dpi), nullptr);
}

std::wstring clock_font(bool date_line) {
    return utf8_to_wide(date_line ? g_settings.date_font : g_settings.time_font);
}

int clock_font_size(bool date_line) { return date_line ? g_settings.date_font_size : g_settings.time_font_size; }

int expanded_clock_width(UINT dpi) {
    HDC dc = GetDC(nullptr);
    if (!dc) return scale(170, dpi);
    SIZE date_size{}, time_size{};
    for (int line = 0; line < 2; ++line) {
        const bool date_line = line == 0;
        const auto value = clock_line(date_line);
        const auto face = clock_font(date_line);
        HFONT font = CreateFontW(-scale(clock_font_size(date_line), dpi), 0, 0, 0,
                                 date_line ? FW_NORMAL : FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face.c_str());
        HGDIOBJ old = SelectObject(dc, font);
        SIZE size{};
        GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()), &size);
        SelectObject(dc, old);
        DeleteObject(font);
        if (date_line) date_size = size; else time_size = size;
    }
    ReleaseDC(nullptr, dc);
    const int cap = scale(520, dpi);
    const int measured_width = static_cast<int>(std::max(date_size.cx, time_size.cx));
    return std::clamp(measured_width + scale(28, dpi), scale(142, dpi), cap);
}

RECT window_work_area(HWND hwnd) {
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(monitor, &info);
    return info.rcWork;
}

void save_clock_position();
void apply_clock_mode(bool refresh_locator);
void sync_taskbar_overlay(bool refresh_locator);
void enforce_overlay_zorder();

void CALLBACK on_foreground_changed(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    if (g_settings.cover_system_clock) enforce_overlay_zorder();
}

void update_clock_shape(bool save_position = false) {
    if (!g_clock) return;
    if (g_settings.cover_system_clock) {
        sync_taskbar_overlay(false);
        return;
    }
    g_clock_dpi = current_dpi(g_clock);
    RECT rect{};
    GetWindowRect(g_clock, &rect);
    RECT work = window_work_area(g_clock);
    const int protrusion = scale(kCollapsedProtrusion, g_clock_dpi);
    int width{};
    int height{};
    if (g_expanded) {
        width = expanded_clock_width(g_clock_dpi);
        height = scale(kClockHeight, g_clock_dpi);
    } else if (g_settings.dock == DockSide::Top) {
        width = scale(kTopTabWidth, g_clock_dpi);
        height = scale(kTopTabHeight, g_clock_dpi);
    } else {
        width = scale(kClockCollapsedWidth, g_clock_dpi);
        height = scale(kClockCollapsedHeight, g_clock_dpi);
    }
    const int old_width = rect.right - rect.left;
    const int old_height = rect.bottom - rect.top;
    int x = rect.left + (old_width - width) / 2;
    int y = rect.top + (old_height - height) / 2;
    switch (g_settings.dock) {
    case DockSide::Left:
        x = g_expanded ? static_cast<int>(work.left) : static_cast<int>(work.left) - width + protrusion;
        break;
    case DockSide::Right:
        x = g_expanded ? static_cast<int>(work.right) - width : static_cast<int>(work.right) - protrusion;
        break;
    case DockSide::Top:
        y = g_expanded ? static_cast<int>(work.top) : static_cast<int>(work.top) - height + protrusion;
        x = std::clamp(x, static_cast<int>(work.left), std::max(static_cast<int>(work.left), static_cast<int>(work.right) - width));
        break;
    case DockSide::None:
    default:
        break;
    }
    if (g_expanded || g_settings.dock == DockSide::None) {
        PixelRect next = clamp_rect_to_work_area({x, y, x + width, y + height},
                                                 {work.left, work.top, work.right, work.bottom});
        x = next.left;
        y = next.top;
    }
    SetWindowPos(g_clock, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE);
    const int radius = scale(g_expanded ? 12 : 9, g_clock_dpi);
    HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, radius, radius);
    if (region) SetWindowRgn(g_clock, region, TRUE);
    if (save_position) save_clock_position();
    InvalidateRect(g_clock, nullptr, TRUE);
}

void refresh_window_titles() {
    if (g_clock) SetWindowTextW(g_clock, is_chinese() ? L"北京时间" : L"Beijing Clock");
    if (g_calendar) SetWindowTextW(g_calendar, is_chinese() ? L"北京时间日历" : L"Beijing Clock Calendar");
    if (g_tray.hWnd) {
        wcscpy_s(g_tray.szTip, is_chinese()
            ? (L"北京时间 v" BEIJING_CLOCK_VERSION_WSTRING)
            : (L"Beijing Time v" BEIJING_CLOCK_VERSION_WSTRING));
        g_tray.uFlags = NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &g_tray);
        g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    }
}

HICON load_app_icon(int size_px) {
    HICON icon = static_cast<HICON>(LoadImageW(g_instance, MAKEINTRESOURCEW(IDI_APP_ICON),
                                              IMAGE_ICON, size_px, size_px, LR_DEFAULTCOLOR));
    if (!icon) icon = LoadIconW(g_instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!icon) icon = LoadIconW(nullptr, IDI_APPLICATION);
    return icon;
}

void install_tray_icon() {
    if (g_tray_icon) {
        DestroyIcon(g_tray_icon);
        g_tray_icon = nullptr;
    }
    const UINT dpi = g_clock_dpi ? g_clock_dpi : 96;
    const int icon_size = GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    g_tray_icon = load_app_icon(icon_size > 0 ? icon_size : 16);

    ZeroMemory(&g_tray, sizeof(g_tray));
    g_tray.cbSize = sizeof(g_tray);
    g_tray.hWnd = g_clock;
    g_tray.uID = kTrayId;
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_tray.uCallbackMessage = kTrayMessage;
    g_tray.hIcon = g_tray_icon;
    wcscpy_s(g_tray.szTip, is_chinese()
        ? (L"北京时间 v" BEIJING_CLOCK_VERSION_WSTRING)
        : (L"Beijing Time v" BEIJING_CLOCK_VERSION_WSTRING));
    Shell_NotifyIconW(NIM_ADD, &g_tray);
    g_tray.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_tray);
}

void remove_tray_icon() {
    if (g_tray.hWnd) Shell_NotifyIconW(NIM_DELETE, &g_tray);
    g_tray.hWnd = nullptr;
    if (g_tray_icon) {
        DestroyIcon(g_tray_icon);
        g_tray_icon = nullptr;
    }
}

void show_calendar();
void hide_calendar();
void set_settings_view(bool enabled, bool save_on_exit = false);
void refresh_control_language();
void refresh_control_theme();
void apply_calendar_window_theme();

void show_tray_menu(POINT point) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, label(Label::Open).c_str());
    AppendMenuW(menu, MF_STRING | (g_settings.cover_system_clock ? MF_CHECKED : 0), 3,
                label(Label::CoverSystemClock).c_str());
    if (g_settings.cover_system_clock) {
        HMENU click_menu = CreatePopupMenu();
        AppendMenuW(click_menu, MF_STRING, 4, label(Label::ActionBeijingCalendar).c_str());
        AppendMenuW(click_menu, MF_STRING, 5, label(Label::ActionSystemPanel).c_str());
        CheckMenuRadioItem(click_menu, 4, 5,
                           g_settings.taskbar_click_action == TaskbarClickAction::SystemNotification ? 5 : 4,
                           MF_BYCOMMAND);
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(click_menu), label(Label::ClickClockAction).c_str());
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 2, label(Label::Exit).c_str());
    SetForegroundWindow(g_clock);
    const UINT selected = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                         point.x, point.y, 0, g_clock, nullptr);
    PostMessageW(g_clock, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (selected == 1) show_calendar();
    if (selected == 2) DestroyWindow(g_clock);
    if (selected == 3) {
        g_settings.cover_system_clock = !g_settings.cover_system_clock;
        g_draft.cover_system_clock = g_settings.cover_system_clock;
        save_settings();
        apply_clock_mode(true);
        if (g_calendar && IsWindowVisible(g_calendar)) InvalidateRect(g_calendar, nullptr, FALSE);
    }
    if (selected == 4 || selected == 5) {
        g_settings.taskbar_click_action = selected == 5
            ? TaskbarClickAction::SystemNotification
            : TaskbarClickAction::Calendar;
        g_draft.taskbar_click_action = g_settings.taskbar_click_action;
        save_settings();
        if (g_calendar && IsWindowVisible(g_calendar)) InvalidateRect(g_calendar, nullptr, FALSE);
    }
}

void layout_settings_controls() {
    if (!g_calendar || !g_date_edit) return;
    const UINT dpi = current_dpi(g_calendar);
    g_calendar_dpi = dpi;
    const auto place = [dpi](HWND control, int x, int y, int width, int height) {
        if (control) SetWindowPos(control, nullptr, scale(x, dpi), scale(y, dpi), scale(width, dpi), scale(height, dpi), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    place(g_date_edit, 40, 120, 178, 20);
    place(g_time_edit, 246, 120, 174, 20);
    place(g_date_font_combo, 32, 190, 294, 160);
    place(g_date_size_combo, 336, 190, 92, 180);
    place(g_time_font_combo, 32, 242, 294, 160);
    place(g_time_size_combo, 336, 242, 92, 180);
    place(g_week_combo, 190, 366, 238, 190);
}

void populate_week_combo() {
    if (!g_week_combo) return;
    const int previous = static_cast<int>(SendMessageW(g_week_combo, CB_GETCURSEL, 0, 0));
    const int target = previous >= 0 ? previous : g_settings.calendar.week_start;
    SendMessageW(g_week_combo, CB_RESETCONTENT, 0, 0);
    for (int day = 0; day < 7; ++day) {
        const auto text = utf8_to_wide(localized_weekday_name(day, g_settings.calendar.language, false));
        SendMessageW(g_week_combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
    }
    SendMessageW(g_week_combo, CB_SETCURSEL, std::clamp(target, 0, 6), 0);
}

void populate_font_combo(HWND combo, const std::string& selected) {
    if (!combo) return;
    static const std::array<const wchar_t*, 6> fonts = {
        L"Microsoft YaHei UI", L"Microsoft YaHei", L"Segoe UI", L"Arial", L"Tahoma", L"Consolas"
    };
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    int selection = 0;
    const auto selected_wide = utf8_to_wide(selected);
    for (std::size_t index = 0; index < fonts.size(); ++index) {
        const LRESULT added = SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(fonts[index]));
        if (selected_wide == fonts[index]) selection = static_cast<int>(added);
    }
    SendMessageW(combo, CB_SETCURSEL, selection, 0);
}

void populate_size_combo(HWND combo, int selected) {
    if (!combo) return;
    static constexpr int sizes[] = {9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28, 32, 36};
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    int selection = 0;
    for (std::size_t index = 0; index < std::size(sizes); ++index) {
        const auto value = std::to_wstring(sizes[index]);
        const LRESULT added = SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value.c_str()));
        if (sizes[index] == selected) selection = static_cast<int>(added);
    }
    SendMessageW(combo, CB_SETCURSEL, selection, 0);
}

std::array<HWND, 7> settings_controls() {
    return {g_date_edit, g_time_edit, g_week_combo, g_date_font_combo,
            g_date_size_combo, g_time_font_combo, g_time_size_combo};
}

void apply_calendar_window_theme() {
    if (!g_calendar) return;
    const DWORD corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(g_calendar, 33, &corner, sizeof(corner));
    const BOOL dark = is_light_theme() ? FALSE : TRUE;
    DwmSetWindowAttribute(g_calendar, 20, &dark, sizeof(dark));
    const COLORREF border = palette().divider;
    DwmSetWindowAttribute(g_calendar, 34, &border, sizeof(border));
}

void refresh_control_theme() {
    if (g_input_brush) {
        DeleteObject(g_input_brush);
        g_input_brush = nullptr;
    }
    g_input_brush = CreateSolidBrush(palette().input_bg);
    const wchar_t* edit_theme = is_light_theme() ? L"Explorer" : L"DarkMode_Explorer";
    const wchar_t* combo_theme = is_light_theme() ? L"Explorer" : L"DarkMode_CFD";
    if (g_date_edit) SetWindowTheme(g_date_edit, edit_theme, nullptr);
    if (g_time_edit) SetWindowTheme(g_time_edit, edit_theme, nullptr);
    for (HWND combo : {g_week_combo, g_date_font_combo, g_date_size_combo, g_time_font_combo, g_time_size_combo}) {
        if (combo) {
            SetWindowTheme(combo, combo_theme, nullptr);
            InvalidateRect(combo, nullptr, TRUE);
        }
    }
    apply_calendar_window_theme();
}

void refresh_control_language() {
    if (!g_calendar || !g_week_combo) return;
    populate_week_combo();
    InvalidateRect(g_calendar, nullptr, FALSE);
}

void ensure_calendar_controls() {
    if (g_date_edit) return;
    const DWORD edit_style = WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL;
    const DWORD combo_style = WS_CHILD | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL;
    g_date_edit = CreateWindowExW(0, L"EDIT", L"", edit_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    g_time_edit = CreateWindowExW(0, L"EDIT", L"", edit_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    g_week_combo = CreateWindowExW(0, WC_COMBOBOXW, L"", combo_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    g_date_font_combo = CreateWindowExW(0, WC_COMBOBOXW, L"", combo_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    g_date_size_combo = CreateWindowExW(0, WC_COMBOBOXW, L"", combo_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    g_time_font_combo = CreateWindowExW(0, WC_COMBOBOXW, L"", combo_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    g_time_size_combo = CreateWindowExW(0, WC_COMBOBOXW, L"", combo_style, 0, 0, 1, 1, g_calendar, nullptr, g_instance, nullptr);
    const UINT dpi = current_dpi(g_calendar);
    g_control_font = CreateFontW(-scale(13, dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    for (HWND control : settings_controls()) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_control_font), TRUE);
    }
    populate_week_combo();
    populate_font_combo(g_date_font_combo, g_settings.date_font);
    populate_font_combo(g_time_font_combo, g_settings.time_font);
    populate_size_combo(g_date_size_combo, g_settings.date_font_size);
    populate_size_combo(g_time_size_combo, g_settings.time_font_size);
    refresh_control_theme();
    refresh_control_language();
    layout_settings_controls();
}

void resize_calendar_popup(bool settings_mode) {
    if (!g_calendar) return;
    const UINT dpi = current_dpi(g_calendar);
    g_calendar_dpi = dpi;
    RECT cur{};
    GetWindowRect(g_calendar, &cur);
    RECT work = window_work_area(g_calendar);
    const int new_w = scale(settings_mode ? kSettingsWidth : kCalendarWidth, dpi);
    const int new_h = scale(settings_mode ? kSettingsHeight : kCalendarHeight, dpi);
    const int margin = scale(12, dpi);
    const PixelRect next = resize_popup_preserving_bounds(
        {cur.left, cur.top, cur.right, cur.bottom},
        {work.left, work.top, work.right, work.bottom},
        new_w, new_h, margin);
    SetWindowPos(g_calendar, HWND_TOPMOST, next.left, next.top,
                 next.right - next.left, next.bottom - next.top, SWP_NOACTIVATE);
}

void set_settings_view(bool enabled, bool save_on_exit) {
    if (!enabled && g_settings_view && !save_on_exit) {
        if (g_settings.theme != g_saved_theme || g_settings.calendar.language != g_saved_language) {
            g_settings.theme = g_saved_theme;
            g_settings.calendar.language = g_saved_language;
            refresh_window_titles();
            refresh_control_theme();
            refresh_control_language();
        }
    }
    g_settings_view = enabled;
    g_ui = {};
    ensure_calendar_controls();
    const int visibility = enabled ? SW_SHOW : SW_HIDE;
    for (HWND control : settings_controls()) {
        ShowWindow(control, visibility);
    }
    if (enabled) {
        g_saved_theme = g_settings.theme;
        g_saved_language = g_settings.calendar.language;
        g_draft.language = g_settings.calendar.language;
        g_draft.theme = g_settings.theme;
        g_draft.weekday = g_settings.weekday;
        g_draft.cover_system_clock = g_settings.cover_system_clock;
        g_draft.taskbar_sync_format = g_settings.taskbar_sync_format;
        g_draft.taskbar_click_action = g_settings.taskbar_click_action;
        g_draft.show_seconds = g_settings.show_seconds;
        g_draft.autostart = query_autostart_registry();
        g_draft.show_lunar = g_settings.calendar.show_lunar;
        g_draft.show_holidays = g_settings.calendar.show_holidays;
        g_draft.show_adjacent_days = g_settings.calendar.show_adjacent_days;
        g_draft.show_week_numbers = g_settings.calendar.show_week_numbers;
        SetWindowTextW(g_date_edit, utf8_to_wide(g_settings.date_format).c_str());
        SetWindowTextW(g_time_edit, utf8_to_wide(g_settings.time_format).c_str());
        SendMessageW(g_week_combo, CB_SETCURSEL, std::clamp(g_settings.calendar.week_start, 0, 6), 0);
        populate_week_combo();
        populate_font_combo(g_date_font_combo, g_settings.date_font);
        populate_font_combo(g_time_font_combo, g_settings.time_font);
        populate_size_combo(g_date_size_combo, g_settings.date_font_size);
        populate_size_combo(g_time_size_combo, g_settings.time_font_size);
        refresh_control_theme();
        layout_settings_controls();
        resize_calendar_popup(true);
        SetFocus(g_date_edit);
    } else {
        resize_calendar_popup(false);
    }
    InvalidateRect(g_calendar, nullptr, FALSE);
}

int combo_int(HWND combo, int fallback) {
    wchar_t value[32]{};
    const int index = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
    if (index < 0) return fallback;
    SendMessageW(combo, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(value));
    const int parsed = _wtoi(value);
    return parsed > 0 ? parsed : fallback;
}

std::string combo_string(HWND combo, const std::string& fallback) {
    const int index = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
    if (index < 0) return fallback;
    const int length = static_cast<int>(SendMessageW(combo, CB_GETLBTEXTLEN, index, 0));
    if (length <= 0 || length > 128) return fallback;
    std::wstring value(static_cast<std::size_t>(length + 1), L'\0');
    SendMessageW(combo, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(value.data()));
    value.resize(static_cast<std::size_t>(length));
    return wide_to_utf8(value);
}

bool save_settings_from_controls() {
    wchar_t date_buffer[128]{};
    wchar_t time_buffer[128]{};
    GetWindowTextW(g_date_edit, date_buffer, static_cast<int>(std::size(date_buffer)));
    GetWindowTextW(g_time_edit, time_buffer, static_cast<int>(std::size(time_buffer)));
    std::wstring date_format = date_buffer;
    std::wstring time_format = time_buffer;
    if (date_format.empty() || time_format.empty()) {
        MessageBoxW(g_calendar, label(Label::EmptyFormat).c_str(), is_chinese() ? L"北京时间" : L"Beijing Clock", MB_OK | MB_ICONINFORMATION);
        return false;
    }
    g_settings.date_format = wide_to_utf8(date_format);
    g_settings.time_format = wide_to_utf8(time_format);
    g_settings.calendar.week_start = std::clamp(static_cast<int>(SendMessageW(g_week_combo, CB_GETCURSEL, 0, 0)), 0, 6);
    g_settings.calendar.language = g_draft.language;
    g_settings.date_font = combo_string(g_date_font_combo, "Microsoft YaHei UI");
    g_settings.time_font = combo_string(g_time_font_combo, "Microsoft YaHei UI");
    g_settings.date_font_size = std::clamp(combo_int(g_date_size_combo, 15), 9, 36);
    g_settings.time_font_size = std::clamp(combo_int(g_time_size_combo, 16), 9, 36);
    g_settings.calendar.show_adjacent_days = g_draft.show_adjacent_days;
    g_settings.calendar.show_week_numbers = g_draft.show_week_numbers;
    g_settings.calendar.show_lunar = g_draft.show_lunar;
    g_settings.calendar.show_holidays = g_draft.show_holidays;
    g_settings.show_seconds = g_draft.show_seconds;
    if (g_draft.autostart != query_autostart_registry()) {
        if (!apply_autostart_registry(g_draft.autostart)) {
            MessageBoxW(g_calendar, is_chinese() ? L"无法修改开机自动启动设置。" : L"Could not update the startup setting.",
                        is_chinese() ? L"北京时间" : L"Beijing Clock", MB_OK | MB_ICONWARNING);
        }
    }
    g_settings.autostart = query_autostart_registry();
    g_settings.cover_system_clock = g_draft.cover_system_clock;
    g_settings.taskbar_sync_format = g_draft.taskbar_sync_format;
    g_settings.taskbar_click_action = g_draft.taskbar_click_action;
    g_settings.theme = g_draft.theme;
    g_settings.weekday = g_draft.weekday;
    refresh_window_titles();
    refresh_control_theme();
    refresh_control_language();
    save_settings();
    apply_clock_mode(true);
    set_settings_view(false, true);
    return true;
}

void show_calendar() {
    if (!g_calendar) return;
    if (IsWindowVisible(g_calendar)) {
        hide_calendar();
        return;
    }
    RECT clock_rect{};
    GetWindowRect(g_clock, &clock_rect);
    HMONITOR monitor = MonitorFromWindow(g_clock, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(monitor, &info);
    g_calendar_dpi = current_dpi(g_clock);
    const int width = scale(g_settings_view ? kSettingsWidth : kCalendarWidth, g_calendar_dpi);
    const int height = scale(g_settings_view ? kSettingsHeight : kCalendarHeight, g_calendar_dpi);
    const int dock_side = g_settings.dock == DockSide::Left ? 1 : g_settings.dock == DockSide::Right ? 2 : 0;
    const int margin = scale(g_settings.cover_system_clock ? 12 : 8, g_calendar_dpi);
    const PixelRect popup = compute_calendar_popup_rect(
        {clock_rect.left, clock_rect.top, clock_rect.right, clock_rect.bottom},
        {info.rcWork.left, info.rcWork.top, info.rcWork.right, info.rcWork.bottom},
        width, height, margin, g_settings.cover_system_clock, dock_side);
    const int x = popup.left;
    const int y = popup.top;
    const auto today = beijing_now().date;
    if (g_view_month < 1 || g_view_month > 12) {
        g_view_year = today.year;
        g_view_month = today.month;
    }
    if (g_selected_date.year == 0) g_selected_date = today;
    g_ui = {};
    if (!g_settings_view) g_ui.opening.reset(0);
    g_suppress_calendar_deactivate = true;
    SetWindowPos(g_calendar, HWND_TOPMOST, x, y, width, height, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    InvalidateRect(g_calendar, nullptr, TRUE);
    InvalidateRect(g_clock, nullptr, FALSE);
    if (g_settings_view) SetFocus(g_date_edit);
    else SetForegroundWindow(g_calendar);
    g_suppress_calendar_deactivate = false;
}

void hide_calendar() {
    if (g_calendar) ShowWindow(g_calendar, SW_HIDE);
    if (!g_clock) return;
    InvalidateRect(g_clock, nullptr, FALSE);
    if (g_settings.cover_system_clock) return;
    if (g_settings.dock == DockSide::None || !g_expanded) return;
    POINT cursor{};
    RECT clock_rect{};
    GetCursorPos(&cursor);
    GetWindowRect(g_clock, &clock_rect);
    if (!PtInRect(&clock_rect, cursor)) {
        g_expanded = false;
        update_clock_shape(true);
    }
}

void reveal_page(int direction = 0) {
    g_ui.direction = direction;
    g_ui.page.reset(0);
    if (g_ui.hover_id >= kCellId || g_ui.hover_id == Year || g_ui.hover_id == Month) g_ui.hover_id = 0;
    std::fill(g_ui.highlights.begin() + kCellId, g_ui.highlights.end(), Transition{});
    InvalidateRect(g_calendar, nullptr, FALSE);
}

void change_month(int amount) {
    if (g_calendar_mode != CalendarMode::Days) return;
    int month = static_cast<int>(g_view_month) + amount;
    int year = g_view_year;
    if (month < 1) { month = 12; --year; }
    if (month > 12) { month = 1; ++year; }
    g_view_year = year;
    g_view_month = static_cast<unsigned>(month);
    reveal_page(amount);
}

void shift_view(int amount) {
    if (g_calendar_mode == CalendarMode::Months) {
        g_view_year += amount;
    } else if (g_calendar_mode == CalendarMode::Years) {
        g_view_year += amount * 12;
    } else {
        change_month(amount);
        return;
    }
    reveal_page(amount);
}

void draw_text(HDC dc, const wchar_t* text, RECT rect, COLORREF color, int size,
               int weight = FW_NORMAL, UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE,
               const wchar_t* face = L"Microsoft YaHei UI") {
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    HFONT font = CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, face);
    HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, text, -1, &rect, flags);
    SelectObject(dc, old);
    DeleteObject(font);
}

struct CalendarLayout {
    int grid_x{};
    int cell_width{};
    int header_y{153};
    int rows_y{198};
    int row_height{42};
    int column_at(int x) const { return x >= grid_x ? (x - grid_x) / cell_width : -1; }
    int row_at(int y) const { return (y - rows_y) / row_height; }
};

CalendarLayout calendar_layout() {
    const int grid_x = g_settings.calendar.show_week_numbers ? 48 : 18;
    const int row_height = (g_settings.calendar.show_lunar || g_settings.calendar.show_holidays) ? 44 : 42;
    return {grid_x, (kCalendarWidth - grid_x - 14) / 7, 153, 198, row_height};
}

constexpr RECT kCloseButtonRect{344, 16, 382, 52};
constexpr RECT kSettingsButtonRect{300, 16, 338, 52};
constexpr RECT kChevronLeft{304, 82, 340, 124};
constexpr RECT kChevronRight{350, 82, 386, 124};
constexpr RECT kFooterPills[4] = {{14, 474, 90, 510}, {94, 474, 170, 510}, {174, 474, 250, 510}, {254, 474, 330, 510}};
constexpr RECT kFooterSettingsPill{334, 474, 386, 510};
constexpr int kPickerLeft = 18;
constexpr int kPickerTop = 152;
constexpr int kPickerWidth = (kCalendarWidth - kPickerLeft - 14) / 3;
constexpr int kPickerHeight = 66;
constexpr RECT kSettingsCloseRect{408, 13, 442, 47};
constexpr RECT kLangPillRect{224, 15, 396, 43};
constexpr RECT kThemePillRect{32, 320, 176, 348};
constexpr RECT kWeekdayPillRect{190, 320, 428, 348};
constexpr RECT kClickActionPillRect{190, 468, 428, 496};
constexpr RECT kBackPillRect{18, 626, 224, 662};
constexpr RECT kSavePillRect{236, 626, 442, 662};

RECT settings_toggle_rect(int index) {
    const int row = index / 2;
    const int col = index % 2;
    const int left = col == 0 ? 30 : 236;
    const int top = (row == 0) ? 430 : (504 + (row - 1) * 36);
    return {left, top, left + 194, top + 32};
}

bool pt_in_rect_dip(RECT r, int x, int y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

void draw_segmented_control(HDC dc, RECT rect, const std::vector<std::wstring>& items,
                            int selected, int hover_base, MotionFrame& frame, Transition& slide,
                            bool disabled = false) {
    const auto& p = palette();
    draw_round_box(dc, rect, 8, p.input_bg, p.input_edge);
    const int count = static_cast<int>(items.size());
    if (count <= 0) return;
    const int total_w = rect.right - rect.left - 4;
    const float seg_w = static_cast<float>(total_w) / count;
    const auto segment = [&](float index) -> RECT {
        const int left = rect.left + 2;
        return {left + std::lround(index * seg_w), rect.top + 2,
                left + std::lround((index + 1) * seg_w), rect.bottom - 2};
    };
    const float position = slide.sample(frame, static_cast<float>(selected), 175);
    for (int i = 0; i < count; ++i) {
        const float hover = g_ui.hover(frame, hover_base + i);
        if (!disabled && hover > 0) {
            const COLORREF bg = mix(p.input_bg, p.hover_bg, hover);
            draw_round_box(dc, segment(static_cast<float>(i)), 6, bg, bg);
        }
    }
    const RECT indicator = segment(position);
    const COLORREF bg = disabled ? p.toggle_off : p.accent;
    draw_round_box(dc, indicator, 6, bg, bg);
    // Clip the contrasting text to the moving highlight, including between labels.
    auto labels = [&](COLORREF color) {
        for (int i = 0; i < count; ++i) {
            draw_text(dc, items[i].c_str(), segment(static_cast<float>(i)), color, 12,
                      i == selected ? FW_SEMIBOLD : FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    };
    const int saved = SaveDC(dc);
    ExcludeClipRect(dc, indicator.left, indicator.top, indicator.right, indicator.bottom);
    labels(disabled ? p.muted : p.secondary);
    RestoreDC(dc, saved);
    const int active = SaveDC(dc);
    IntersectClipRect(dc, indicator.left, indicator.top, indicator.right, indicator.bottom);
    labels(disabled ? p.text : p.accent_text);
    RestoreDC(dc, active);
}

int hit_test_settings(int x, int y) {
    if (pt_in_rect_dip(kSettingsCloseRect, x, y)) return 1;
    if (pt_in_rect_dip(kLangPillRect, x, y)) {
        const int mid = (kLangPillRect.left + kLangPillRect.right) / 2;
        return x < mid ? 10 : 11;
    }
    if (pt_in_rect_dip(kThemePillRect, x, y)) {
        const int mid = (kThemePillRect.left + kThemePillRect.right) / 2;
        return x < mid ? 20 : 21;
    }
    if (pt_in_rect_dip(kWeekdayPillRect, x, y)) {
        const int w = (kWeekdayPillRect.right - kWeekdayPillRect.left) / 3;
        if (x < kWeekdayPillRect.left + w) return 30;
        if (x < kWeekdayPillRect.left + 2 * w) return 31;
        return 32;
    }
    if (g_draft.cover_system_clock && pt_in_rect_dip(kClickActionPillRect, x, y)) {
        const int mid = (kClickActionPillRect.left + kClickActionPillRect.right) / 2;
        return x < mid ? 60 : 61;
    }
    for (int i = 0; i < 8; ++i) {
        if (i == 1 && !g_draft.cover_system_clock) continue;
        if (pt_in_rect_dip(settings_toggle_rect(i), x, y)) return 40 + i;
    }
    if (pt_in_rect_dip(kBackPillRect, x, y)) return 50;
    if (pt_in_rect_dip(kSavePillRect, x, y)) return 51;
    return 0;
}

int hit_test_calendar(int x, int y) {
    if (pt_in_rect_dip(kCloseButtonRect, x, y)) return Close;
    if (pt_in_rect_dip(kSettingsButtonRect, x, y)) return Settings;
    if (pt_in_rect_dip(kChevronLeft, x, y)) return Previous;
    if (pt_in_rect_dip(kChevronRight, x, y)) return Next;
    if (g_calendar_mode != CalendarMode::Days) {
        if (x < kPickerLeft || y < kPickerTop) return 0;
        const int col = (x - kPickerLeft) / kPickerWidth;
        const int row = (y - kPickerTop) / kPickerHeight;
        return col < 3 && row < 4 ? kCellId + row * 3 + col : 0;
    }
    if (pt_in_rect_dip(g_year_hit, x, y)) return Year;
    if (pt_in_rect_dip(g_month_hit, x, y)) return Month;
    if (pt_in_rect_dip(kFooterSettingsPill, x, y)) return FooterSettings;
    for (int i = 0; i < 4; ++i) {
        if (pt_in_rect_dip(kFooterPills[i], x, y)) return kFooterId + i;
    }
    const auto layout = calendar_layout();
    const int col = layout.column_at(x);
    const int row = layout.row_at(y);
    if (y < layout.rows_y || col < 0 || col >= 7 || row >= 6) return 0;
    const int index = row * 7 + col;
    if (!g_settings.calendar.show_adjacent_days &&
        !make_calendar(g_view_year, g_view_month, g_settings.calendar)[index].in_displayed_month) return 0;
    return kCellId + index;
}

void draw_header_button(HDC dc, RECT rect, float hover) {
    const auto& p = palette();
    draw_round_box(dc, rect, 8, mix(p.button_bg, p.hover_bg, hover), mix(p.button_edge, p.accent, hover * 0.6f));
}

void draw_calendar_content(HDC dc, MotionFrame& frame) {
    const auto& p = palette();

    if (g_settings_view) {
        draw_text(dc, label(Label::Settings).c_str(), {20, 12, 130, 46}, p.text, 20, FW_SEMIBOLD);
        draw_text(dc, L"v" BEIJING_CLOCK_VERSION_WSTRING,
                  {is_chinese() ? 70 : 108, 17, 212, 44}, p.muted, 12, FW_NORMAL);
        draw_segmented_control(dc, kLangPillRect, {label(Label::Chinese), label(Label::English)},
                               g_draft.language == Language::Chinese ? 0 : 1, 10, frame, g_ui.language);
        draw_header_button(dc, kSettingsCloseRect, g_ui.hover(frame, 1));
        draw_icon_close(dc, kSettingsCloseRect, p.text, 1.7f);

        HPEN top_div = CreatePen(PS_SOLID, 1, p.divider);
        HGDIOBJ old_div = SelectObject(dc, top_div);
        MoveToEx(dc, 0, 54, nullptr);
        LineTo(dc, kSettingsWidth, 54);
        SelectObject(dc, old_div);
        DeleteObject(top_div);

        // Card 1: Format & Typography
        draw_round_box(dc, {18, 64, 442, 280}, 10, p.card_bg, p.card_edge);
        draw_text(dc, label(Label::SectionFormat).c_str(), {32, 72, 280, 92}, p.accent, 12, FW_SEMIBOLD);
        draw_text(dc, label(Label::DateFormat).c_str(), {32, 95, 226, 112}, p.secondary, 12, FW_SEMIBOLD);
        draw_text(dc, label(Label::TimeFormat).c_str(), {238, 95, 428, 112}, p.secondary, 12, FW_SEMIBOLD);
        draw_round_box(dc, {32, 115, 226, 145}, 7, p.input_bg, p.input_edge);
        draw_round_box(dc, {238, 115, 428, 145}, 7, p.input_bg, p.input_edge);
        draw_text(dc, label(Label::FormatHint).c_str(), {32, 149, 428, 166}, p.muted, 11);
        draw_text(dc, label(Label::DateFont).c_str(), {32, 171, 326, 188}, p.secondary, 12, FW_SEMIBOLD);
        draw_text(dc, label(Label::FontSize).c_str(), {336, 171, 428, 188}, p.secondary, 12, FW_SEMIBOLD);
        draw_text(dc, label(Label::TimeFont).c_str(), {32, 223, 326, 240}, p.secondary, 12, FW_SEMIBOLD);
        draw_text(dc, label(Label::FontSize).c_str(), {336, 223, 428, 240}, p.secondary, 12, FW_SEMIBOLD);

        // Card 2: Appearance & Calendar
        draw_round_box(dc, {18, 290, 442, 412}, 10, p.card_bg, p.card_edge);
        draw_text(dc, label(Label::ThemeMode).c_str(), {32, 300, 176, 316}, p.secondary, 12, FW_SEMIBOLD);
        draw_text(dc, label(Label::ClockWeekday).c_str(), {190, 300, 428, 316}, p.secondary, 12, FW_SEMIBOLD);
        draw_segmented_control(dc, kThemePillRect, {label(Label::ThemeDark), label(Label::ThemeLight)},
                               g_draft.theme == Theme::Dark ? 0 : 1, 20, frame, g_ui.theme);
        const std::wstring wk_off = is_chinese() ? L"不显示" : L"Off";
        const std::wstring wk_short = is_chinese() ? L"简短" : L"Short";
        const std::wstring wk_long = is_chinese() ? L"完整" : L"Full";
        const int wk_sel = g_draft.weekday == WeekdayMode::Off ? 0 : g_draft.weekday == WeekdayMode::Short ? 1 : 2;
        draw_segmented_control(dc, kWeekdayPillRect, {wk_off, wk_short, wk_long}, wk_sel, 30, frame, g_ui.weekday);
        draw_text(dc, label(Label::WeekStart).c_str(), {32, 366, 176, 396}, p.secondary, 13, FW_SEMIBOLD);

        // Card 3: Display & System toggles
        draw_round_box(dc, {18, 422, 442, 616}, 10, p.card_bg, p.card_edge);
        const Label toggle_labels[8] = {
            Label::CoverSystemClock, Label::SyncSettingsFormat,
            Label::ShowSeconds, Label::AutoStart,
            Label::Lunar, Label::Holidays,
            Label::AdjacentDays, Label::WeekNumbers
        };
        const bool toggle_vals[8] = {
            g_draft.cover_system_clock, g_draft.taskbar_sync_format,
            g_draft.show_seconds, g_draft.autostart,
            g_draft.show_lunar, g_draft.show_holidays,
            g_draft.show_adjacent_days, g_draft.show_week_numbers
        };
        for (int i = 0; i < 8; ++i) {
            const RECT tile = settings_toggle_rect(i);
            const bool disabled = (i == 1 && !g_draft.cover_system_clock);
            const float hover = g_ui.hover(frame, 40 + i);
            if (!disabled && hover > 0) {
                const COLORREF bg = mix(p.card_bg, p.hover_bg, hover);
                draw_round_box(dc, tile, 7, bg, bg);
            }
            const COLORREF text_color = disabled ? p.muted : p.text;
            draw_text(dc, label(toggle_labels[i]).c_str(),
                      {tile.left + 8, tile.top, tile.right - 42, tile.bottom},
                      text_color, 13, FW_NORMAL, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            RECT sw{tile.right - 38, tile.top + 8, tile.right - 6, tile.top + 24};
            const float pos = g_ui.switches[i].sample(frame, !disabled && toggle_vals[i] ? 1.0f : 0.0f, 155);
            draw_toggle_switch(dc, sw, pos, mix(p.toggle_off, p.accent, pos));
        }
        draw_text(dc, label(Label::ClickClockAction).c_str(), {38, 468, 184, 496},
                  g_draft.cover_system_clock ? p.secondary : p.muted, 13, FW_NORMAL,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        draw_segmented_control(dc, kClickActionPillRect,
                               {label(Label::ActionBeijingCalendar), label(Label::ActionSystemPanel)},
                               g_draft.taskbar_click_action == TaskbarClickAction::SystemNotification ? 1 : 0,
                               60, frame, g_ui.click_action, !g_draft.cover_system_clock);

        // Footer buttons
        draw_header_button(dc, kBackPillRect, g_ui.hover(frame, 50));
        draw_text(dc, label(Label::Back).c_str(), kBackPillRect, p.text, 13, FW_SEMIBOLD,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const COLORREF save_bg = mix(p.accent, p.accent_hover, g_ui.hover(frame, 51));
        draw_round_box(dc, kSavePillRect, 8, save_bg, save_bg);
        draw_text(dc, label(Label::Save).c_str(), kSavePillRect, p.accent_text, 13, FW_SEMIBOLD,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        HPEN outer = CreatePen(PS_SOLID, 1, p.divider);
        HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        HGDIOBJ old_outer = SelectObject(dc, outer);
        Rectangle(dc, 0, 0, kSettingsWidth, kSettingsHeight);
        SelectObject(dc, old_brush);
        SelectObject(dc, old_outer);
        DeleteObject(outer);
        return;
    }

    draw_text(dc, utf8_to_wide(format_long_date(g_selected_date, g_settings.calendar.language)).c_str(),
              {22, 16, 326, 52}, p.text, 21, FW_SEMIBOLD);
    draw_header_button(dc, kSettingsButtonRect, g_ui.hover(frame, Settings));
    draw_header_button(dc, kCloseButtonRect, g_ui.hover(frame, Close));
    draw_icon_settings_dots(dc, kSettingsButtonRect, p.text);
    draw_icon_close(dc, kCloseButtonRect, p.text, 1.8f);

    const wchar_t* ui_face = L"Microsoft YaHei UI";

    // 标题行：Days 模式下“年份 / 月份”两段可点击；Months 显示年份；Years 显示年份区间。
    g_year_hit = {};
    g_month_hit = {};
    if (g_calendar_mode == CalendarMode::Days) {
        const std::wstring year_text = is_chinese() ? std::to_wstring(g_view_year) + L"年" : std::to_wstring(g_view_year);
        const std::wstring month_text = utf8_to_wide(localized_month_name(g_view_month, g_settings.calendar.language));
        HFONT title_font = CreateFontW(-21, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                       DEFAULT_PITCH | FF_DONTCARE, ui_face);
        HGDIOBJ old_font = SelectObject(dc, title_font);
        SIZE year_size{}, month_size{};
        GetTextExtentPoint32W(dc, year_text.c_str(), static_cast<int>(year_text.size()), &year_size);
        GetTextExtentPoint32W(dc, month_text.c_str(), static_cast<int>(month_text.size()), &month_size);
        SelectObject(dc, old_font);
        DeleteObject(title_font);
        int x = 22;
        if (is_chinese()) {
            g_year_hit = {x, 82, x + year_size.cx + 4, 124};
            g_month_hit = {g_year_hit.right, 82, g_year_hit.right + month_size.cx + 6, 124};
        } else {
            g_month_hit = {x, 82, x + month_size.cx + 6, 124};
            g_year_hit = {g_month_hit.right, 82, g_month_hit.right + year_size.cx + 4, 124};
        }
        draw_text(dc, year_text.c_str(), g_year_hit, mix(p.text, p.accent, g_ui.hover(frame, Year)), 21, FW_SEMIBOLD);
        draw_text(dc, month_text.c_str(), g_month_hit, mix(p.text, p.accent, g_ui.hover(frame, Month)), 21, FW_SEMIBOLD);
    } else if (g_calendar_mode == CalendarMode::Months) {
        const std::wstring title = is_chinese() ? std::to_wstring(g_view_year) + L"年" : std::to_wstring(g_view_year);
        draw_text(dc, title.c_str(), {22, 82, 270, 124}, p.text, 21, FW_SEMIBOLD);
    } else {
        const std::wstring title = std::to_wstring(g_view_year - 5) + L" - " + std::to_wstring(g_view_year + 6);
        draw_text(dc, title.c_str(), {22, 82, 270, 124}, p.text, 21, FW_SEMIBOLD);
    }
    for (const bool left : {true, false}) {
        const float hover = g_ui.hover(frame, left ? Previous : Next);
        RECT arrow = left ? kChevronLeft : kChevronRight;
        if (hover > 0) {
            const COLORREF bg = mix(p.background, p.button_bg, hover);
            draw_round_box(dc, {arrow.left, arrow.top + 3, arrow.right, arrow.bottom - 3}, 10, bg, bg);
            OffsetRect(&arrow, std::lround((left ? -2 : 2) * hover), 0);
        }
        draw_icon_chevron(dc, arrow, left, mix(p.muted, p.accent, hover), 2.2f);
    }

    const float remaining = 1.0f - g_ui.page.sample(frame, 1, 185);
    const int dx = std::lround(g_ui.direction * 14 * remaining);
    const int dy = g_ui.direction == 0 ? std::lround(7 * remaining) : 0;

    if (g_calendar_mode != CalendarMode::Days) {
        // 年份 / 月份选择网格：3 列 × 4 行。
        for (int index = 0; index < 12; ++index) {
            const int x = kPickerLeft + (index % 3) * kPickerWidth + dx;
            const int y = kPickerTop + (index / 3) * kPickerHeight + dy;
            bool is_current = false;
            std::wstring text;
            if (g_calendar_mode == CalendarMode::Months) {
                text = utf8_to_wide(localized_month_name(static_cast<unsigned>(index + 1), g_settings.calendar.language));
                is_current = index + 1 == static_cast<int>(g_view_month);
            } else {
                text = std::to_wstring(g_view_year - 5 + index);
                is_current = g_view_year - 5 + index == g_view_year;
            }
            const float hover = g_ui.hover(frame, kCellId + index);
            if (is_current || hover > 0) {
                const COLORREF bg = is_current ? p.accent : mix(p.background, p.hover_bg, hover);
                draw_round_box(dc, {x + 6, y + 8, x + kPickerWidth - 6, y + kPickerHeight - 8}, 12, bg, bg);
            }
            draw_text(dc, text.c_str(), {x, y, x + kPickerWidth, y + kPickerHeight},
                      is_current ? p.accent_text : p.secondary, 16,
                      is_current ? FW_SEMIBOLD : FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        if (remaining > 0) draw_fade(dc, {0, 140, kCalendarWidth, 464}, p.background, std::lround(160 * remaining));
        return;
    }

    const auto layout = calendar_layout();
    const auto order = weekday_order(g_settings.calendar.week_start);
    for (int col = 0; col < 7; ++col) {
        const auto name = utf8_to_wide(localized_weekday_name(order[static_cast<std::size_t>(col)], g_settings.calendar.language, true));
        draw_text(dc, name.c_str(), {layout.grid_x + col * layout.cell_width, layout.header_y,
                  layout.grid_x + (col + 1) * layout.cell_width, layout.header_y + 33},
                  p.secondary, is_chinese() ? 17 : 15, FW_SEMIBOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    const bool sub_line = g_settings.calendar.show_lunar || g_settings.calendar.show_holidays;
    const auto cells = make_calendar(g_view_year, g_view_month, g_settings.calendar);
    const auto today = beijing_now().date;
    const float selection = g_ui.selection.sample(frame, 1, 170);
    const int grid_state = SaveDC(dc);
    IntersectClipRect(dc, 0, 188, kCalendarWidth, 464);
    for (int index = 0; index < static_cast<int>(cells.size()); ++index) {
        const int row = index / 7;
        const int col = index % 7;
        const int x = layout.grid_x + col * layout.cell_width + dx;
        const int y = layout.rows_y + row * layout.row_height + dy;
        const auto& cell = cells[static_cast<std::size_t>(index)];
        if (!cell.in_displayed_month && !g_settings.calendar.show_adjacent_days) continue;
        const float hover = g_ui.hover(frame, kCellId + index);
        const bool selected = cell.date == g_selected_date;
        const bool is_today = cell.date == today;
        const auto festival = g_settings.calendar.show_holidays ? festival_for_date(cell.date) : std::nullopt;
        std::optional<LunarDate> lunar;
        if (g_settings.calendar.show_lunar) lunar = lunar_date(cell.date);
        if (hover > 0) {
            const COLORREF bg = mix(p.background, p.accent, hover * (is_light_theme() ? 0.11f : 0.14f));
            draw_round_box(dc, {x + 2, y - 1, x + layout.cell_width - 2, y + layout.row_height - 2}, 14, bg, bg);
        }
        if (selected || is_today) {
            const int cx = x + layout.cell_width / 2;
            const int cy = y + (sub_line ? 12 : layout.row_height / 2);
            const int inset = selected ? std::lround(3 * (1 - selection)) : 1;
            draw_round_box(dc, {cx - 17 + inset, cy - 12 + inset, cx + 17 - inset, cy + 12 - inset},
                           24, selected ? p.accent : CLR_INVALID, selected ? p.accent : p.today_outline);
        }
        const COLORREF number_color = selected ? p.accent_text
                              : (festival && festival->statutory ? p.festival_statutory
                              : (cell.in_displayed_month ? p.text : p.muted));
        const std::wstring number = std::to_wstring(cell.date.day);
        if (sub_line) {
            draw_text(dc, number.c_str(), {x, y, x + layout.cell_width, y + 24}, number_color, 17,
                      selected ? FW_SEMIBOLD : FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            std::wstring sub_text;
            COLORREF sub_color = cell.in_displayed_month ? p.muted : p.adjacent_sub;
            if (festival) {
                sub_text = utf8_to_wide(is_chinese() ? festival->name_zh : festival->name_en);
                sub_color = festival->statutory ? p.festival_statutory : p.festival_other;
            } else if (lunar) {
                sub_text = utf8_to_wide(lunar_cell_text(*lunar));
            }
            if (!sub_text.empty()) {
                draw_text(dc, sub_text.c_str(), {x, y + 25, x + layout.cell_width, y + layout.row_height},
                          sub_color, 9, FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        } else {
            draw_text(dc, number.c_str(), {x, y, x + layout.cell_width, y + layout.row_height}, number_color, 18,
                      selected ? FW_SEMIBOLD : FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    if (g_settings.calendar.show_week_numbers) {
        for (int row = 0; row < 6; ++row) {
            const auto week = std::to_wstring(iso_week_for_row(cells, row, g_settings.calendar.week_start));
            const int y = layout.rows_y + row * layout.row_height + dy;
            draw_text(dc, week.c_str(), {2 + dx, y, layout.grid_x - 4 + dx, y + layout.row_height}, p.muted, 14, FW_SEMIBOLD,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    RestoreDC(dc, grid_state);
    if (remaining > 0) draw_fade(dc, {0, 188, kCalendarWidth, 464}, p.background, std::lround(160 * remaining));

    HPEN divider = CreatePen(PS_SOLID, 1, p.divider);
    HGDIOBJ old_divider = SelectObject(dc, divider);
    MoveToEx(dc, 0, 464, nullptr);
    LineTo(dc, kCalendarWidth, 464);
    SelectObject(dc, old_divider);
    DeleteObject(divider);

    // 页脚：四个开关胶囊 + 设置胶囊。
    const bool pill_on[4] = {g_settings.calendar.show_adjacent_days, g_settings.calendar.show_week_numbers,
                             g_settings.calendar.show_lunar, g_settings.calendar.show_holidays};
    const Label pill_labels[4] = {Label::AdjacentShort, Label::WeekShort, Label::LunarShort, Label::FestShort};
    for (int i = 0; i < 4; ++i) {
        const RECT& pill = kFooterPills[i];
        const float pos = g_ui.switches[i].sample(frame, pill_on[i] ? 1.0f : 0.0f, 155);
        const float hover = g_ui.hover(frame, kFooterId + i);
        const COLORREF bg = mix(p.pill_off_bg, p.pill_on_bg, pos);
        const COLORREF edge = mix(p.pill_off_edge, p.pill_on_edge, pos);
        draw_round_box(dc, pill, 10, mix(bg, p.accent, 0.08f * hover), mix(edge, p.accent, 0.65f * hover));
        draw_text(dc, label(pill_labels[i]).c_str(), {pill.left + 9, pill.top, pill.left + 46, pill.bottom},
                  p.pill_text, 12, FW_NORMAL, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT toggle{pill.right - 30, pill.top + 11, pill.right - 8, pill.top + 25};
        draw_toggle_switch(dc, toggle, pos, mix(p.toggle_off, p.accent, pos));
    }
    const float hover = g_ui.hover(frame, FooterSettings);
    draw_round_box(dc, kFooterSettingsPill, 10, mix(p.pill_off_bg, p.hover_bg, hover), mix(p.pill_off_edge, p.accent, hover));
    draw_text(dc, label(Label::Settings).c_str(), kFooterSettingsPill, p.accent, 12, FW_SEMIBOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void draw_calendar(HDC dc, MotionFrame& frame) {
    set_dc_layout(dc, g_calendar_dpi);
    const RECT client{0, 0, g_settings_view ? kSettingsWidth : kCalendarWidth,
                      g_settings_view ? kSettingsHeight : kCalendarHeight};
    const COLORREF bg = palette().background;
    SetDCBrushColor(dc, bg);
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetBkMode(dc, TRANSPARENT);
    const float lift = g_settings_view ? 0 : 1 - g_ui.opening.sample(frame, 1, 190);
    SetViewportOrgEx(dc, 0, std::lround(scale(9, g_calendar_dpi) * lift), nullptr);
    draw_calendar_content(dc, frame);
    SetViewportOrgEx(dc, 0, 0, nullptr);
    if (lift > 0) draw_fade(dc, client, bg, std::lround(180 * lift));
}

void save_clock_position() {
    if (!g_clock || g_settings.cover_system_clock) return;
    RECT rect{};
    GetWindowRect(g_clock, &rect);
    RECT work = window_work_area(g_clock);
    switch (g_settings.dock) {
    case DockSide::Left:
        g_settings.clock_x = work.left;
        g_settings.clock_y = rect.top;
        break;
    case DockSide::Right:
        g_settings.clock_x = static_cast<int>(work.right) - expanded_clock_width(g_clock_dpi);
        g_settings.clock_y = rect.top;
        break;
    case DockSide::Top:
        g_settings.clock_x = rect.left;
        g_settings.clock_y = work.top;
        break;
    case DockSide::None:
    default:
        g_settings.clock_x = rect.left;
        g_settings.clock_y = rect.top;
        break;
    }
    save_settings();
}

void enforce_overlay_zorder() {
    if (!g_clock || !g_settings.cover_system_clock) return;
    if (!g_taskbar_info.found || !g_taskbar_info.taskbar_visible ||
        is_fullscreen_active_on_monitor(g_taskbar_info.taskbar_hwnd, g_clock, g_calendar)) {
        if (IsWindowVisible(g_clock)) ShowWindow(g_clock, SW_HIDE);
        g_overlay_hidden = true;
        return;
    }
    if (g_overlay_hidden || !IsWindowVisible(g_clock)) {
        g_overlay_hidden = false;
        ShowWindow(g_clock, SW_SHOWNOACTIVATE);
    }
    if (!is_window_above(g_clock, g_taskbar_info.taskbar_hwnd)) {
        SetWindowPos(g_clock, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

void sync_taskbar_overlay(bool refresh_locator) {
    if (!g_clock || !g_settings.cover_system_clock) return;
    if (refresh_locator || !g_taskbar_info.found) {
        g_taskbar_info = g_locator.locate(g_clock_dpi);
        if (g_taskbar_info.found) {
            g_taskbar_appearance = sample_taskbar_appearance(g_taskbar_info);
        }
    }
    if (!g_taskbar_info.found || !g_taskbar_info.taskbar_visible ||
        is_fullscreen_active_on_monitor(g_taskbar_info.taskbar_hwnd, g_clock, g_calendar)) {
        if (IsWindowVisible(g_clock)) ShowWindow(g_clock, SW_HIDE);
        g_overlay_hidden = true;
        return;
    }
    g_overlay_hidden = false;
    const PixelRect& r = g_taskbar_info.clock_rect;
    SetWindowRgn(g_clock, nullptr, FALSE);
    SetWindowPos(g_clock, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_clock_dpi = current_dpi(g_clock);
    InvalidateRect(g_clock, nullptr, FALSE);
}

void apply_clock_mode(bool refresh_locator) {
    if (!g_clock) return;
    g_clock_highlight.reset(0);
    if (g_settings.cover_system_clock) {
        g_dragging = false;
        g_moved = false;
        g_clock_hovered = false;
        SetLayeredWindowAttributes(g_clock, 0, 255, LWA_ALPHA);
        SetTimer(g_clock, 3, 350, nullptr);
        if (!g_fg_hook) {
            g_fg_hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                                        nullptr, on_foreground_changed, 0, 0,
                                        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        }
        sync_taskbar_overlay(refresh_locator);
    } else {
        KillTimer(g_clock, 3);
        if (g_fg_hook) {
            UnhookWinEvent(g_fg_hook);
            g_fg_hook = nullptr;
        }
        g_overlay_hidden = false;
        g_clock_hovered = false;
        SetLayeredWindowAttributes(g_clock, 0, 238, LWA_ALPHA);
        POINT primary{0, 0};
        HMONITOR monitor = MonitorFromPoint(primary, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitor_info{sizeof(monitor_info)};
        GetMonitorInfoW(monitor, &monitor_info);
        g_clock_dpi = current_dpi(g_clock);
        const int expanded_width = expanded_clock_width(g_clock_dpi);
        const int collapsed_width = scale(kClockCollapsedWidth, g_clock_dpi);
        const int clock_height = scale(kClockHeight, g_clock_dpi);
        int x = g_settings.clock_x;
        int y = g_settings.clock_y;
        if (x == -1 || y == -1) {
            g_settings.dock = DockSide::Right;
            x = monitor_info.rcWork.right - collapsed_width;
            y = monitor_info.rcWork.top + (monitor_info.rcWork.bottom - monitor_info.rcWork.top - clock_height) / 2;
            g_expanded = false;
        } else {
            g_expanded = g_settings.dock == DockSide::None;
        }
        SetWindowPos(g_clock, HWND_TOPMOST, x, y,
                     g_expanded ? expanded_width : collapsed_width, clock_height,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        update_clock_shape(false);
    }
}

int fit_font_size(HDC dc, const std::wstring& text, const wchar_t* face,
                  int desired_size, int weight, int max_width, int max_height) {
    int size = std::min(desired_size, std::max(7, max_height));
    while (size > 7) {
        HFONT font = CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, face);
        HGDIOBJ old = SelectObject(dc, font);
        RECT rc{0, 0, 0, 0};
        DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rc,
                  DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);
        DeleteObject(font);
        if ((rc.right - rc.left) <= max_width) break;
        --size;
    }
    return size;
}

void finish_clock_drag() {
    if (!g_clock) return;
    RECT rect{};
    GetWindowRect(g_clock, &rect);
    const RECT work = window_work_area(g_clock);
    PixelRect bounds{rect.left, rect.top, rect.right, rect.bottom};
    const PixelRect work_area{work.left, work.top, work.right, work.bottom};
    bounds = clamp_rect_to_work_area(bounds, work_area);
    const EdgeContact contact = detect_edge_contact(bounds, work_area);
    if (contact.left) g_settings.dock = DockSide::Left;
    else if (contact.right) g_settings.dock = DockSide::Right;
    else if (contact.top) g_settings.dock = DockSide::Top;
    else g_settings.dock = DockSide::None;
    SetWindowPos(g_clock, HWND_TOPMOST, bounds.left, bounds.top, bounds.right - bounds.left,
                 bounds.bottom - bounds.top, SWP_NOACTIVATE);
    g_expanded = true;
    update_clock_shape(false);
    save_clock_position();
}

void on_dpi_changed(HWND hwnd, UINT dpi, RECT* suggested, bool clock) {
    if (!dpi) dpi = 96;
    if (clock) {
        g_clock_dpi = dpi;
        if (suggested) SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                                    suggested->right - suggested->left, suggested->bottom - suggested->top,
                                    SWP_NOZORDER | SWP_NOACTIVATE);
        update_clock_shape(true);
    } else {
        g_calendar_dpi = dpi;
        const int width = scale(g_settings_view ? kSettingsWidth : kCalendarWidth, dpi);
        const int height = scale(g_settings_view ? kSettingsHeight : kCalendarHeight, dpi);
        const int x = suggested ? suggested->left : 0;
        const int y = suggested ? suggested->top : 0;
        SetWindowPos(hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        if (g_control_font) {
            HFONT replacement = CreateFontW(-scale(13, dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                            DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
            for (HWND control : settings_controls()) {
                if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
            }
            DeleteObject(g_control_font);
            g_control_font = replacement;
        }
        layout_settings_controls();
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

LRESULT CALLBACK calendar_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_NCHITTEST: {
        const LRESULT hit = DefWindowProcW(hwnd, message, wparam, lparam);
        if (hit != HTCLIENT) return hit;
        POINT cursor{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
        ScreenToClient(hwnd, &cursor);
        const int x = unscale(cursor.x, current_dpi(hwnd));
        const int y = unscale(cursor.y, current_dpi(hwnd));
        if (g_settings_view) {
            if (y >= 0 && y < 54 && hit_test_settings(x, y) == 0) return HTCAPTION;
            return hit;
        }
        // 顶部日期栏（避开右侧设置/关闭按钮）作为可拖动标题区。
        if (y >= 0 && y < 64 && x >= 0 && x < 292) return HTCAPTION;
        return hit;
    }
    case WM_CREATE:
        g_calendar_dpi = current_dpi(hwnd);
        SetTimer(hwnd, 2, 60000, nullptr);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = reinterpret_cast<HDC>(wparam);
        const auto& p = palette();
        SetTextColor(hdc, p.text);
        SetBkColor(hdc, p.input_bg);
        if (!g_input_brush) g_input_brush = CreateSolidBrush(p.input_bg);
        return reinterpret_cast<LRESULT>(g_input_brush);
    }
    case WM_TIMER:
        if (wparam == 2 || wparam == kMotionTimer) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_SHOWWINDOW:
        if (!wparam) {
            g_calendar_timer.update(hwnd, false);
            g_calendar_tracking_mouse = false;
        }
        break;
    case WM_SETTINGCHANGE:
        g_animations_enabled = animations_enabled();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC screen_dc = BeginPaint(hwnd, &paint);
        RECT client_px{};
        GetClientRect(hwnd, &client_px);
        const int px_w = std::max<int>(1, client_px.right - client_px.left);
        const int px_h = std::max<int>(1, client_px.bottom - client_px.top);
        HDC mem_dc = CreateCompatibleDC(screen_dc);
        HBITMAP mem_bmp = CreateCompatibleBitmap(screen_dc, px_w, px_h);
        HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);
        MotionFrame frame{GetTickCount64(), g_animations_enabled};
        draw_calendar(mem_dc, frame);
        g_calendar_timer.update(hwnd, frame.running);
        SetMapMode(mem_dc, MM_TEXT);
        SetViewportOrgEx(mem_dc, 0, 0, nullptr);
        BitBlt(screen_dc, 0, 0, px_w, px_h, mem_dc, 0, 0, SRCCOPY);
        SelectObject(mem_dc, old_bmp);
        DeleteObject(mem_bmp);
        DeleteDC(mem_dc);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_DPICHANGED:
        on_dpi_changed(hwnd, LOWORD(wparam), reinterpret_cast<RECT*>(lparam), false);
        return 0;
    case WM_MOUSEMOVE: {
        if (!g_calendar_tracking_mouse) {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            g_calendar_tracking_mouse = TrackMouseEvent(&tme) != FALSE;
        }
        const int x = unscale(GET_X_LPARAM(lparam), current_dpi(hwnd));
        const int y = unscale(GET_Y_LPARAM(lparam), current_dpi(hwnd));
        const int next_hover = g_settings_view ? hit_test_settings(x, y) : hit_test_calendar(x, y);
        if (next_hover != g_ui.hover_id) {
            g_ui.hover_id = next_hover;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_calendar_tracking_mouse = false;
        if (g_ui.hover_id != 0) {
            g_ui.hover_id = 0;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP: {
        const int x = unscale(GET_X_LPARAM(lparam), current_dpi(hwnd));
        const int y = unscale(GET_Y_LPARAM(lparam), current_dpi(hwnd));
        if (g_settings_view) {
            const int hit = hit_test_settings(x, y);
            if (hit == 1) {
                set_settings_view(false, false);
                hide_calendar();
            } else if (hit == 10 || hit == 11) {
                const Language lang = hit == 10 ? Language::Chinese : Language::English;
                if (g_draft.language != lang) {
                    g_draft.language = lang;
                    g_settings.calendar.language = lang;
                    refresh_window_titles();
                    refresh_control_language();
                }
            } else if (hit == 20 || hit == 21) {
                const Theme next_theme = hit == 20 ? Theme::Dark : Theme::Light;
                if (g_draft.theme != next_theme) {
                    g_draft.theme = next_theme;
                    g_settings.theme = next_theme;
                    refresh_control_theme();
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            } else if (hit >= 30 && hit <= 32) {
                g_draft.weekday = hit == 30 ? WeekdayMode::Off : hit == 31 ? WeekdayMode::Short : WeekdayMode::Long;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (hit >= 40 && hit <= 47) {
                switch (hit - 40) {
                case 0: g_draft.cover_system_clock = !g_draft.cover_system_clock; break;
                case 1:
                    if (g_draft.cover_system_clock) g_draft.taskbar_sync_format = !g_draft.taskbar_sync_format;
                    break;
                case 2: g_draft.show_seconds = !g_draft.show_seconds; break;
                case 3: g_draft.autostart = !g_draft.autostart; break;
                case 4: g_draft.show_lunar = !g_draft.show_lunar; break;
                case 5: g_draft.show_holidays = !g_draft.show_holidays; break;
                case 6: g_draft.show_adjacent_days = !g_draft.show_adjacent_days; break;
                case 7: g_draft.show_week_numbers = !g_draft.show_week_numbers; break;
                default: break;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (hit == 60 || hit == 61) {
                if (g_draft.cover_system_clock) {
                    g_draft.taskbar_click_action = (hit == 61)
                        ? TaskbarClickAction::SystemNotification
                        : TaskbarClickAction::Calendar;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            } else if (hit == 50) {
                set_settings_view(false, false);
            } else if (hit == 51) {
                save_settings_from_controls();
            }
            return 0;
        }
        const int hit = hit_test_calendar(x, y);
        if (hit == Close) {
            hide_calendar();
        } else if (hit == Settings || hit == FooterSettings) {
            set_settings_view(true);
        } else if (hit == Previous || hit == Next) {
            shift_view(hit == Previous ? -1 : 1);
        } else if (hit == Year || hit == Month) {
            g_calendar_mode = hit == Year ? CalendarMode::Years : CalendarMode::Months;
            reveal_page();
        } else if (hit >= kCellId) {
            const int index = hit - kCellId;
            if (g_calendar_mode == CalendarMode::Years) {
                g_view_year += index - 5;
                g_calendar_mode = CalendarMode::Months;
                reveal_page();
            } else if (g_calendar_mode == CalendarMode::Months) {
                g_view_month = static_cast<unsigned>(index + 1);
                g_calendar_mode = CalendarMode::Days;
                reveal_page();
            } else {
                const auto cells = make_calendar(g_view_year, g_view_month, g_settings.calendar);
                const auto& cell = cells[index];
                g_selected_date = cell.date;
                g_ui.selection.reset(0);
                if (!cell.in_displayed_month) {
                    const int direction = cell.date < Date{g_view_year, g_view_month, 1} ? -1 : 1;
                    g_view_year = cell.date.year;
                    g_view_month = cell.date.month;
                    reveal_page(direction);
                } else {
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
        } else if (hit >= kFooterId && hit < kFooterId + 4) {
            bool* toggles[4] = {&g_settings.calendar.show_adjacent_days, &g_settings.calendar.show_week_numbers,
                                &g_settings.calendar.show_lunar, &g_settings.calendar.show_holidays};
            bool& toggle = *toggles[hit - kFooterId];
            toggle = !toggle;
            save_settings();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (!g_settings_view) shift_view(GET_WHEEL_DELTA_WPARAM(wparam) > 0 ? -1 : 1);
        return 0;
    case WM_COMMAND:
        return 0;
    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE) {
            if (g_settings_view) set_settings_view(false, false);
            else hide_calendar();
        }
        if (g_settings_view && wparam == VK_RETURN) {
            HWND focused = GetFocus();
            bool combo_open = false;
            for (HWND combo : {g_week_combo, g_date_font_combo, g_date_size_combo, g_time_font_combo, g_time_size_combo}) {
                if (combo && (focused == combo || IsChild(combo, focused)) && SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0)) {
                    combo_open = true;
                    break;
                }
            }
            if (!combo_open) save_settings_from_controls();
        }
        if (!g_settings_view && wparam == VK_LEFT) shift_view(-1);
        if (!g_settings_view && wparam == VK_RIGHT) shift_view(1);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wparam) == WA_INACTIVE && !g_suppress_calendar_deactivate) hide_calendar();
        return 0;
    case WM_CLOSE:
        hide_calendar();
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT CALLBACK clock_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (g_taskbar_created && message == g_taskbar_created) {
        install_tray_icon();
        if (g_settings.cover_system_clock) sync_taskbar_overlay(true);
        return 0;
    }
    switch (message) {
    case WM_CREATE:
        g_clock_dpi = current_dpi(hwnd);
        SetTimer(hwnd, 1, 1000, nullptr);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        if (wparam == 1) {
            if (g_settings.cover_system_clock) {
                ++g_overlay_tick;
                if (g_overlay_tick % 5 == 0) sync_taskbar_overlay(true);
                else InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (wparam == 3) {
            enforce_overlay_zorder();
        } else if (wparam == kMotionTimer) {
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_SHOWWINDOW:
        if (!wparam) {
            g_clock_timer.update(hwnd, false);
            g_clock_hovered = false;
            g_tracking_mouse = false;
            g_clock_highlight.reset(0);
        }
        break;
    case WM_SETTINGCHANGE:
        g_animations_enabled = animations_enabled();
        InvalidateRect(hwnd, nullptr, FALSE);
        [[fallthrough]];
    case WM_DISPLAYCHANGE:
        if (g_settings.cover_system_clock) sync_taskbar_overlay(true);
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_SETCURSOR:
        if (g_settings.cover_system_clock) {
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        } else {
            SetCursor(LoadCursorW(nullptr, g_dragging ? IDC_SIZEALL : IDC_HAND));
        }
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC screen_dc = BeginPaint(hwnd, &paint);
        RECT client_px{};
        GetClientRect(hwnd, &client_px);
        const int px_w = std::max<int>(1, client_px.right - client_px.left);
        const int px_h = std::max<int>(1, client_px.bottom - client_px.top);
        HDC mem_dc = CreateCompatibleDC(screen_dc);
        HBITMAP mem_bmp = CreateCompatibleBitmap(screen_dc, px_w, px_h);
        HGDIOBJ old_bmp = SelectObject(mem_dc, mem_bmp);

        set_dc_layout(mem_dc, g_clock_dpi);
        const int width = std::max(1, unscale(px_w, g_clock_dpi));
        MotionFrame frame{GetTickCount64(), g_animations_enabled};
        const bool highlighted = g_clock_hovered || (g_calendar && IsWindowVisible(g_calendar));
        const float hover = g_clock_highlight.sample(frame, highlighted ? 1.0f : 0.0f, 155);
        g_clock_timer.update(hwnd, frame.running);
        if (g_settings.cover_system_clock) {
            const int height = std::max(1, unscale(px_h, g_clock_dpi));
            RECT bg_rect{0, 0, width, height};
            HBRUSH bg_brush = CreateSolidBrush(g_taskbar_appearance.bg);
            FillRect(mem_dc, &bg_rect, bg_brush);
            DeleteObject(bg_brush);

            if (hover > 0) {
                const int pad_x = std::min(3, width / 6);
                const int pad_y = std::min(4, height / 6);
                const COLORREF bg = mix(g_taskbar_appearance.bg, g_taskbar_appearance.hover_bg, hover);
                draw_round_box(mem_dc, {pad_x, pad_y, width - pad_x, height - pad_y}, 6, bg, bg);
            }

            std::wstring top_line;
            std::wstring bottom_line;
            std::wstring top_face;
            std::wstring bottom_face;
            int top_desired = 12;
            int bottom_desired = 12;
            if (g_settings.taskbar_sync_format) {
                top_line = clock_line(false);
                bottom_line = clock_line(true);
                top_face = utf8_to_wide(g_settings.time_font);
                bottom_face = utf8_to_wide(g_settings.date_font);
                top_desired = std::min(g_settings.time_font_size, 14);
                bottom_desired = std::min(g_settings.date_font_size, 13);
            } else {
                const auto now = beijing_now();
                top_line = utf8_to_wide(format_time(now, "HH:mm:ss", g_settings.show_seconds));
                bottom_line = utf8_to_wide(format_date(now.date, "yyyy/MM/dd"));
                top_face = L"Segoe UI";
                bottom_face = L"Segoe UI";
            }

            const int pad_y = std::max(2, height / 10);
            const int half_h = std::max(8, (height - 2 * pad_y) / 2);
            const int max_text_w = std::max(8, width - 4);
            const int max_text_h = std::max(8, half_h - 1);
            const int top_size = fit_font_size(mem_dc, top_line, top_face.c_str(), top_desired,
                                               FW_NORMAL, max_text_w, max_text_h);
            const int bottom_size = fit_font_size(mem_dc, bottom_line, bottom_face.c_str(), bottom_desired,
                                                  FW_NORMAL, max_text_w, max_text_h);
            draw_text(mem_dc, top_line.c_str(), {2, pad_y, width - 2, pad_y + half_h},
                      g_taskbar_appearance.text, top_size, FW_NORMAL,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, top_face.c_str());
            draw_text(mem_dc, bottom_line.c_str(), {2, pad_y + half_h, width - 2, height - pad_y},
                      g_taskbar_appearance.text, bottom_size, FW_NORMAL,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, bottom_face.c_str());
        } else {
            const auto height = g_expanded ? kClockHeight : kClockCollapsedHeight;
            const auto& p = palette();
            draw_round_box(mem_dc, {0, 0, width, height}, 12, mix(p.clock_bg, p.accent, 0.08f * hover),
                           mix(p.clock_border, p.accent, 0.75f * hover));
            if (g_expanded) {
                const auto date = clock_line(true);
                const auto time = clock_line(false);
                draw_text(mem_dc, date.c_str(), {4, 5, width - 4, 31}, p.clock_text, g_settings.date_font_size,
                          FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, utf8_to_wide(g_settings.date_font).c_str());
                draw_text(mem_dc, time.c_str(), {4, 31, width - 4, 57}, p.clock_text, g_settings.time_font_size,
                          FW_SEMIBOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, utf8_to_wide(g_settings.time_font).c_str());
            }
            // 收起状态：只画圆角凸条，不绘制任何文字
        }

        SetMapMode(mem_dc, MM_TEXT);
        SetViewportOrgEx(mem_dc, 0, 0, nullptr);
        BitBlt(screen_dc, 0, 0, px_w, px_h, mem_dc, 0, 0, SRCCOPY);
        SelectObject(mem_dc, old_bmp);
        DeleteObject(mem_bmp);
        DeleteDC(mem_dc);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_DPICHANGED:
        if (g_settings.cover_system_clock) {
            g_clock_dpi = LOWORD(wparam) ? LOWORD(wparam) : 96;
            sync_taskbar_overlay(true);
        } else {
            on_dpi_changed(hwnd, LOWORD(wparam), reinterpret_cast<RECT*>(lparam), true);
        }
        if (g_tray.hWnd) {
            const int icon_size = GetSystemMetricsForDpi(SM_CXSMICON, g_clock_dpi ? g_clock_dpi : 96);
            HICON updated = load_app_icon(icon_size > 0 ? icon_size : 16);
            if (updated) {
                if (g_tray_icon) DestroyIcon(g_tray_icon);
                g_tray_icon = updated;
                g_tray.hIcon = g_tray_icon;
                g_tray.uFlags = NIF_ICON;
                Shell_NotifyIconW(NIM_MODIFY, &g_tray);
                g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
            }
        }
        return 0;
    case WM_MOUSEMOVE:
        if (!g_clock_hovered && !g_dragging) {
            g_clock_hovered = true;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        if (g_settings.cover_system_clock) {
            if (!g_tracking_mouse) {
                TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, hwnd, 0};
                g_tracking_mouse = TrackMouseEvent(&tracking) != FALSE;
            }
            return 0;
        }
        if (g_dragging && (wparam & MK_LBUTTON)) {
            POINT cursor{};
            GetCursorPos(&cursor);
            const int dx = cursor.x - g_drag_start.x;
            const int dy = cursor.y - g_drag_start.y;
            const int threshold_x = std::max(scale(4, g_clock_dpi), GetSystemMetrics(SM_CXDRAG));
            const int threshold_y = std::max(scale(4, g_clock_dpi), GetSystemMetrics(SM_CYDRAG));
            if (std::abs(dx) > threshold_x || std::abs(dy) > threshold_y) g_moved = true;
            if (g_moved) {
                g_settings.dock = DockSide::None;
                RECT rect{};
                GetWindowRect(hwnd, &rect);
                PixelRect moved{g_window_start.x + dx, g_window_start.y + dy,
                                g_window_start.x + dx + (rect.right - rect.left),
                                g_window_start.y + dy + (rect.bottom - rect.top)};
                POINT monitor_point{cursor.x, cursor.y};
                HMONITOR monitor = MonitorFromPoint(monitor_point, MONITOR_DEFAULTTONEAREST);
                MONITORINFO info{sizeof(info)};
                GetMonitorInfoW(monitor, &info);
                moved = clamp_rect_to_work_area(moved, {info.rcWork.left, info.rcWork.top, info.rcWork.right, info.rcWork.bottom});
                SetWindowPos(hwnd, HWND_TOPMOST, moved.left, moved.top, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
            }
            return 0;
        }
        if (!g_tracking_mouse) {
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, hwnd, 0};
            g_tracking_mouse = TrackMouseEvent(&tracking) != FALSE;
        }
        if (!g_dragging && g_settings.dock != DockSide::None && !g_expanded) {
            g_expanded = true;
            update_clock_shape(false);
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, hwnd, 0};
            g_tracking_mouse = TrackMouseEvent(&tracking) != FALSE;
        }
        return 0;
    case WM_MOUSELEAVE:
        g_tracking_mouse = false;
        if (g_clock_hovered) {
            g_clock_hovered = false;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        if (g_settings.cover_system_clock) return 0;
        if (!g_dragging && g_settings.dock != DockSide::None && g_expanded && !IsWindowVisible(g_calendar)) {
            g_expanded = false;
            update_clock_shape(false);
            save_clock_position();
        }
        return 0;
    case WM_LBUTTONDOWN: {
        if (g_settings.cover_system_clock) return 0;
        g_dragging = true;
        g_moved = false;
        GetCursorPos(&g_drag_start);
        RECT rect{};
        GetWindowRect(hwnd, &rect);
        g_window_start = {rect.left, rect.top};
        SetCapture(hwnd);
        return 0;
    }
    case WM_LBUTTONUP:
        if (g_settings.cover_system_clock) {
            if (g_settings.taskbar_click_action == TaskbarClickAction::SystemNotification) {
                if (g_calendar && IsWindowVisible(g_calendar)) hide_calendar();
                open_windows_notification_center();
            } else {
                show_calendar();
            }
            return 0;
        }
        if (g_dragging) {
            g_dragging = false;
            ReleaseCapture();
            if (g_moved) finish_clock_drag();
            else show_calendar();
        }
        return 0;
    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
        if (g_dragging) {
            g_dragging = false;
            if (g_moved) finish_clock_drag();
        }
        return 0;
    case WM_RBUTTONUP: {
        POINT point{};
        GetCursorPos(&point);
        show_tray_menu(point);
        return 0;
    }
    case kTrayMessage: {
        const UINT event = LOWORD(lparam);
        if (event == NIN_SELECT || event == NIN_KEYSELECT || event == WM_LBUTTONUP || event == WM_LBUTTONDBLCLK) show_calendar();
        else if (event == WM_CONTEXTMENU || event == WM_RBUTTONUP) {
            POINT point{};
            GetCursorPos(&point);
            show_tray_menu(point);
        }
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 3);
        if (g_fg_hook) {
            UnhookWinEvent(g_fg_hook);
            g_fg_hook = nullptr;
        }
        remove_tray_icon();
        if (g_calendar) DestroyWindow(g_calendar);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

bool register_window_classes() {
    HICON large_icon = load_app_icon(GetSystemMetrics(SM_CXICON));
    HICON small_icon = load_app_icon(GetSystemMetrics(SM_CXSMICON));

    WNDCLASSEXW clock_class{sizeof(clock_class)};
    clock_class.style = CS_HREDRAW | CS_VREDRAW;
    clock_class.lpfnWndProc = clock_proc;
    clock_class.hInstance = g_instance;
    clock_class.hCursor = LoadCursorW(nullptr, IDC_HAND);
    clock_class.hIcon = large_icon;
    clock_class.hIconSm = small_icon;
    clock_class.hbrBackground = nullptr;
    clock_class.lpszClassName = kClockClass;
    if (!RegisterClassExW(&clock_class)) return false;

    WNDCLASSEXW calendar_class{sizeof(calendar_class)};
    calendar_class.style = CS_HREDRAW | CS_VREDRAW;
    calendar_class.lpfnWndProc = calendar_proc;
    calendar_class.hInstance = g_instance;
    calendar_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    calendar_class.hIcon = large_icon;
    calendar_class.hIconSm = small_icon;
    calendar_class.hbrBackground = nullptr;
    calendar_class.lpszClassName = kCalendarClass;
    return RegisterClassExW(&calendar_class) != 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    g_instance = instance;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HRESULT com_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    gdiplus_init();
    g_clock_dpi = GetDpiForSystem();
    if (!g_clock_dpi) g_clock_dpi = 96;
    g_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    g_mutex = CreateMutexW(nullptr, TRUE, L"Local\\BeijingClock.SingleInstance");
    if (!g_mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (g_mutex) CloseHandle(g_mutex);
        return 0;
    }

    load_settings();
    const auto today = beijing_now().date;
    g_selected_date = today;
    g_view_year = today.year;
    g_view_month = today.month;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    if (!register_window_classes()) return 1;

    POINT primary{0, 0};
    HMONITOR monitor = MonitorFromPoint(primary, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitor_info{sizeof(monitor_info)};
    GetMonitorInfoW(monitor, &monitor_info);
    const int expanded_width = expanded_clock_width(g_clock_dpi);
    const int collapsed_width = scale(kClockCollapsedWidth, g_clock_dpi);
    const int clock_height = scale(kClockHeight, g_clock_dpi);
    int x = g_settings.clock_x;
    int y = g_settings.clock_y;
    if (x == -1 || y == -1) {
        g_settings.dock = DockSide::Right;
        x = monitor_info.rcWork.right - collapsed_width;
        y = monitor_info.rcWork.top + (monitor_info.rcWork.bottom - monitor_info.rcWork.top - clock_height) / 2;
        g_expanded = false;
    } else {
        const int saved_width = g_settings.dock == DockSide::None ? expanded_width : collapsed_width;
        if (g_settings.dock == DockSide::None) {
            const int right_edge = x + saved_width;
            if (std::abs(x - monitor_info.rcWork.left) <= scale(2, g_clock_dpi)) g_settings.dock = DockSide::Left;
            else if (std::abs(right_edge - monitor_info.rcWork.right) <= scale(2, g_clock_dpi)) g_settings.dock = DockSide::Right;
        }
        g_expanded = g_settings.dock == DockSide::None;
    }
    if (g_settings.dock == DockSide::Left) x = monitor_info.rcWork.left;
    if (g_settings.dock == DockSide::Right) x = monitor_info.rcWork.right - collapsed_width;
    if (g_settings.dock == DockSide::Top) y = monitor_info.rcWork.top;

    g_clock = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, kClockClass,
                              is_chinese() ? L"北京时间" : L"Beijing Clock", WS_POPUP, x, y,
                              expanded_width, clock_height, nullptr, nullptr, instance, nullptr);
    if (!g_clock) return 1;
    SetLayeredWindowAttributes(g_clock, 0, 238, LWA_ALPHA);
    g_calendar = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kCalendarClass,
                                 is_chinese() ? L"北京时间日历" : L"Beijing Clock Calendar",
                                 WS_POPUP | WS_CLIPCHILDREN, 0, 0,
                                 scale(kCalendarWidth, g_clock_dpi), scale(kCalendarHeight, g_clock_dpi),
                                 nullptr, nullptr, instance, nullptr);
    if (!g_calendar) {
        DestroyWindow(g_clock);
        return 1;
    }
    apply_calendar_window_theme();
    g_clock_dpi = current_dpi(g_clock);
    g_calendar_dpi = current_dpi(g_calendar);
    install_tray_icon();
    apply_clock_mode(true);
    UpdateWindow(g_clock);
    if (!g_settings.cover_system_clock) save_clock_position();

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (g_calendar && IsWindowVisible(g_calendar) && IsDialogMessageW(g_calendar, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (g_control_font) DeleteObject(g_control_font);
    if (g_input_brush) DeleteObject(g_input_brush);
    if (g_mutex) {
        ReleaseMutex(g_mutex);
        CloseHandle(g_mutex);
    }
    gdiplus_shutdown();
    if (SUCCEEDED(com_hr)) CoUninitialize();
    return static_cast<int>(message.wParam);
}
