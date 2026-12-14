#pragma once

#include <array>
#include <chrono>
#include <string>
#include <vector>

namespace beijing_clock {

struct Date {
    int year{};
    unsigned month{};
    unsigned day{};

    auto operator<=>(const Date&) const = default;
};

struct DateTime {
    Date date;
    int hour{};
    int minute{};
    int second{};
};

struct CalendarCell {
    Date date;
    bool in_displayed_month{};
};

enum class Language {
    Chinese,
    English
};

struct CalendarSettings {
    int week_start{};
    bool show_adjacent_days{true};
    bool show_week_numbers{false};
    Language language{Language::Chinese};
    bool show_lunar{true};
    bool show_holidays{true};
};

DateTime beijing_now(std::chrono::system_clock::time_point utc_now = std::chrono::system_clock::now());
bool is_leap_year(int year);
unsigned days_in_month(int year, unsigned month);
int weekday(Date date); // Sunday = 0
unsigned iso_week_number(Date date);
unsigned iso_week_for_row(const std::vector<CalendarCell>& cells, int row, int week_start);
std::string localized_month_name(unsigned month, Language language);
std::string localized_weekday_name(int weekday, Language language, bool abbreviated);
std::vector<int> weekday_order(int week_start);
std::vector<CalendarCell> make_calendar(int year, unsigned month, const CalendarSettings& settings);
std::string format_date(Date date, const std::string& format);
std::string format_time(const DateTime& date_time, const std::string& format, bool show_seconds = true);
std::string format_long_date(Date date, Language language = Language::English);

} // namespace beijing_clock
