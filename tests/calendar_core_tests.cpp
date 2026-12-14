#include "calendar_core.h"
#include "lunar_calendar.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace beijing_clock;
using namespace std::chrono;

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
    const auto utc_before_midnight = sys_days{year{2026} / December / 13} + hours{16} + minutes{59} + seconds{59};
    const auto beijing_before = beijing_now(utc_before_midnight);
    expect(beijing_before.date == Date{2026, 12, 14}, "UTC + 8 crosses into next Beijing day");
    expect(beijing_before.hour == 0 && beijing_before.minute == 59 && beijing_before.second == 59,
           "UTC + 8 gives correct time");

    const auto utc_epoch = sys_days{year{2024} / January / 1} - seconds{1};
    const auto beijing_epoch = beijing_now(utc_epoch);
    expect(beijing_epoch.date == Date{2024, 1, 1}, "UTC year boundary converts to Beijing date");
    expect(beijing_epoch.hour == 7 && beijing_epoch.minute == 59 && beijing_epoch.second == 59,
           "UTC year boundary converts to Beijing time");

    expect(is_leap_year(2000), "century divisible by 400 is leap year");
    expect(!is_leap_year(1900), "century not divisible by 400 is common year");
    expect(is_leap_year(2024) && days_in_month(2024, 2) == 29, "leap February has 29 days");
    expect(days_in_month(2026, 2) == 28 && days_in_month(2026, 12) == 31, "month lengths are correct");

    CalendarSettings sunday{};
    const auto december = make_calendar(2026, 12, sunday);
    expect(december.size() == 42, "calendar has six complete weeks");
    expect(december.front().date == Date{2026, 11, 29}, "Sunday-start calendar begins on correct day");
    expect(december.front().in_displayed_month == false, "calendar marks leading adjacent date");
    expect(december[14].date == Date{2026, 12, 13} && december[14].in_displayed_month,
           "calendar places the 13th in correct cell");

    CalendarSettings monday{1, true, false};
    const auto monday_grid = make_calendar(2026, 12, monday);
    expect(monday_grid.front().date == Date{2026, 11, 30}, "Monday-start calendar begins on Monday");
    expect(iso_week_number({2021, 1, 1}) == 53, "ISO week belongs to previous year at January boundary");
    expect(iso_week_number({2021, 1, 4}) == 1, "ISO week starts on first Monday of the year");
    expect(iso_week_number({2024, 12, 30}) == 1, "ISO week belongs to following year at December boundary");
    expect(format_date({2026, 12, 3}, "yyyy-MM-dd") == "2026-12-03", "date format tokens expand");
    expect(format_time({{2026, 12, 3}, 0, 5, 9}, "HH:mm:ss") == "00:05:09", "time format tokens expand");
    expect(format_time({{2026, 12, 3}, 13, 5, 9}, "h:mm:ss") == "1:05:09", "12-hour token expands");
    expect(format_time({{2026, 12, 3}, 16, 5, 9}, "HH:mm:ss", false) == "16:05", "seconds are omitted when disabled");
    expect(format_time({{2026, 12, 3}, 13, 5, 9}, "h:mm:ss", false) == "1:05", "12-hour omits seconds too");
    expect(format_long_date({2026, 12, 13}) == "Sunday, December 13", "long date defaults to English");
    expect(format_long_date({2026, 12, 13}, Language::Chinese) == "2026年12月13日 星期日", "long date supports Chinese");
    expect(localized_month_name(12, Language::Chinese) == "12月", "Chinese month name is localized");
    expect(localized_weekday_name(1, Language::English, true) == "Mon", "English weekday abbreviation is localized");
    expect(localized_weekday_name(1, Language::Chinese, true) == "一", "Chinese weekday abbreviation is localized");
    const auto order = weekday_order(2);
    expect(order == std::vector<int>({2, 3, 4, 5, 6, 0, 1}), "weekday order follows selected start");
    expect(iso_week_for_row(december, 0, 0) == 49, "Sunday-start row week uses the Monday in that row");
    expect(iso_week_for_row(monday_grid, 0, 1) == 49, "Monday-start row week is correct");
    for (int start = 0; start < 7; ++start) {
        CalendarSettings settings{start, true, true};
        const auto grid = make_calendar(2026, 12, settings);
        expect(grid.size() == 42 && beijing_clock::weekday(grid.front().date) == start, "each week-start setting aligns grid");
    }

    // 农历换算锚点：Windows 中国农历历法生成的数据表。
    const auto spring2026 = lunar_date({2026, 2, 17});
    expect(spring2026 && spring2026->month == 1 && spring2026->day == 1 && !spring2026->leap,
           "2026-02-17 is lunar new year");
    const auto spring2027 = lunar_date({2027, 2, 6});
    expect(spring2027 && spring2027->month == 1 && spring2027->day == 1, "2027-02-06 is lunar new year");
    const auto mid_autumn = lunar_date({2026, 9, 25});
    expect(mid_autumn && mid_autumn->month == 8 && mid_autumn->day == 15, "2026-09-25 is Mid-Autumn");
    const auto duanwu = lunar_date({2026, 6, 19});
    expect(duanwu && duanwu->month == 5 && duanwu->day == 5, "2026-06-19 is Dragon Boat Festival");
    const auto spring2024 = lunar_date({2024, 2, 10});
    expect(spring2024 && spring2024->month == 1 && spring2024->day == 1, "2024-02-10 is lunar new year");
    expect(lunar_date({1901, 1, 1}) == std::nullopt, "lunar lookup before table start is empty");
    const auto leap_check = lunar_date({2025, 7, 25});
    expect(leap_check && leap_check->leap && leap_check->month == 6, "2025 has leap sixth month");

    const auto new_year = festival_for_date({2026, 1, 1});
    expect(new_year && new_year->statutory && new_year->name_zh == "元旦节", "solar statutory holiday detected");
    const auto cny_fest = festival_for_date({2026, 2, 17});
    expect(cny_fest && cny_fest->statutory && cny_fest->lunar_based && cny_fest->name_zh == "春节",
           "Spring Festival detected via lunar date");
    const auto mid_fest = festival_for_date({2026, 9, 25});
    expect(mid_fest && !mid_fest->statutory && mid_fest->name_zh == "中秋节", "Mid-Autumn festival detected");
    const auto lunar_text = lunar_cell_text(*mid_autumn);
    expect(lunar_text == "十五", "lunar cell text shows the day name for non-first days");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "All calendar core tests passed.\n";
    return EXIT_SUCCESS;
}
