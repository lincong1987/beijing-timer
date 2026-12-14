#include "calendar_core.h"

#include <chrono>
#include <cstdio>
#include <string_view>

namespace beijing_clock {
namespace {

using namespace std::chrono;

std::string two_digits(unsigned value) {
    char buffer[8]{};
    std::snprintf(buffer, sizeof(buffer), "%02u", value);
    return buffer;
}

std::string padded_year(int year, int width) {
    char buffer[16]{};
    std::snprintf(buffer, sizeof(buffer), width == 2 ? "%02d" : "%04d", width == 2 ? year % 100 : year);
    return buffer;
}

std::string format_tokens(const std::string& input, const std::vector<std::pair<std::string, std::string>>& tokens) {
    std::string output;
    for (std::size_t i = 0; i < input.size();) {
        bool matched = false;
        for (const auto& [token, value] : tokens) {
            if (input.compare(i, token.size(), token) == 0) {
                output += value;
                i += token.size();
                matched = true;
                break;
            }
        }
        if (!matched) output += input[i++];
    }
    return output;
}

} // namespace

DateTime beijing_now(std::chrono::system_clock::time_point utc_now) {
    const auto utc_seconds = floor<seconds>(utc_now);
    const auto beijing = utc_seconds + hours{8};
    const auto day_point = floor<days>(beijing);
    const year_month_day ymd{day_point};
    const hh_mm_ss time{beijing - day_point};
    return {{int(ymd.year()), unsigned(ymd.month()), unsigned(ymd.day())},
            int(time.hours().count()), int(time.minutes().count()), int(time.seconds().count())};
}

bool is_leap_year(int year) {
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

unsigned days_in_month(int year, unsigned month) {
    if (month < 1 || month > 12) return 0;
    const year_month_day_last month_end{std::chrono::year{year}, std::chrono::month_day_last{std::chrono::month{month}}};
    return unsigned(month_end.day());
}

int weekday(Date date) {
    const sys_days day_point = year{date.year} / month{date.month} / day{date.day};
    return int(std::chrono::weekday{day_point}.c_encoding());
}

unsigned iso_week_number(Date date) {
    const sys_days value = year{date.year} / month{date.month} / day{date.day};
    const int iso_day = int(std::chrono::weekday{value}.iso_encoding());
    const int ordinal = int((value - sys_days{year{date.year} / January / 1}).count()) + 1;
    int week = (ordinal - iso_day + 10) / 7;
    const auto weeks_in_year = [](int year_value) {
        const int january_first = int(std::chrono::weekday{sys_days{year{year_value} / January / 1}}.iso_encoding());
        return ((is_leap_year(year_value) && january_first == 3) || january_first == 4) ? 53U : 52U;
    };
    if (week < 1) return weeks_in_year(date.year - 1);
    if (week > static_cast<int>(weeks_in_year(date.year))) return 1;
    return static_cast<unsigned>(week);
}

unsigned iso_week_for_row(const std::vector<CalendarCell>& cells, int row, int week_start) {
    if (row < 0 || row >= 6 || cells.size() < static_cast<std::size_t>((row + 1) * 7)) return 0;
    const int monday_column = (1 - (week_start % 7 + 7) % 7 + 7) % 7;
    return iso_week_number(cells[static_cast<std::size_t>(row * 7 + monday_column)].date);
}

std::vector<int> weekday_order(int week_start) {
    const int start = (week_start % 7 + 7) % 7;
    std::vector<int> order;
    order.reserve(7);
    for (int column = 0; column < 7; ++column) order.push_back((start + column) % 7);
    return order;
}

std::string localized_month_name(unsigned month_value, Language language) {
    static constexpr const char* english[] = {"January", "February", "March", "April", "May", "June", "July",
                                               "August", "September", "October", "November", "December"};
    static constexpr const char* chinese[] = {"1月", "2月", "3月", "4月", "5月", "6月", "7月", "8月", "9月", "10月", "11月", "12月"};
    if (month_value < 1 || month_value > 12) return {};
    return language == Language::Chinese ? chinese[month_value - 1] : english[month_value - 1];
}

std::string localized_weekday_name(int weekday_value, Language language, bool abbreviated) {
    static constexpr const char* english_long[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static constexpr const char* english_short[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static constexpr const char* chinese_long[] = {"星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"};
    static constexpr const char* chinese_short[] = {"日", "一", "二", "三", "四", "五", "六"};
    if (weekday_value < 0 || weekday_value > 6) return {};
    if (language == Language::Chinese) return abbreviated ? chinese_short[weekday_value] : chinese_long[weekday_value];
    return abbreviated ? english_short[weekday_value] : english_long[weekday_value];
}

std::vector<CalendarCell> make_calendar(int year_value, unsigned month_value, const CalendarSettings& settings) {
    std::vector<CalendarCell> cells;
    if (month_value < 1 || month_value > 12) return cells;
    cells.reserve(42);
    const Date first{year_value, month_value, 1};
    const int week_start = (settings.week_start % 7 + 7) % 7;
    const int offset = (weekday(first) - week_start + 7) % 7;
    const sys_days first_day = year{year_value} / month{month_value} / day{1};
    const sys_days grid_start = first_day - days{offset};
    const unsigned count = days_in_month(year_value, month_value);
    for (int index = 0; index < 42; ++index) {
        const year_month_day ymd{grid_start + days{index}};
        const Date cell_date{int(ymd.year()), unsigned(ymd.month()), unsigned(ymd.day())};
        cells.push_back({cell_date, cell_date.year == year_value && cell_date.month == month_value && cell_date.day <= count});
    }
    return cells;
}

std::string format_date(Date date, const std::string& format) {
    return format_tokens(format, {{"yyyy", padded_year(date.year, 4)}, {"yy", padded_year(date.year, 2)},
                                  {"MM", two_digits(date.month)}, {"M", std::to_string(date.month)},
                                  {"dd", two_digits(date.day)}, {"d", std::to_string(date.day)}});
}

std::string strip_seconds_tokens(const std::string& format) {
    std::string output;
    for (std::size_t i = 0; i < format.size();) {
        const bool seconds = format.compare(i, 2, "ss") == 0 || format[i] == 's';
        if (seconds) {
            i += format.compare(i, 2, "ss") == 0 ? 2 : 1;
            if (!output.empty() && (output.back() == ':' || output.back() == ',' || output.back() == ' ')) output.pop_back();
            continue;
        }
        output += format[i++];
    }
    return output;
}

std::string format_time(const DateTime& date_time, const std::string& format, bool show_seconds) {
    const std::string effective = show_seconds ? format : strip_seconds_tokens(format);
    return format_tokens(effective, {{"HH", two_digits(unsigned(date_time.hour))}, {"H", std::to_string(date_time.hour)},
                                  {"hh", two_digits(unsigned((date_time.hour + 11) % 12 + 1))},
                                  {"h", std::to_string((date_time.hour + 11) % 12 + 1)},
                                  {"mm", two_digits(unsigned(date_time.minute))}, {"m", std::to_string(date_time.minute)},
                                  {"ss", two_digits(unsigned(date_time.second))}, {"s", std::to_string(date_time.second)}});
}

std::string format_long_date(Date date, Language language) {
    if (language == Language::Chinese) {
        return std::to_string(date.year) + "年" + std::to_string(date.month) + "月" +
               std::to_string(date.day) + "日 " + localized_weekday_name(weekday(date), language, false);
    }
    return localized_weekday_name(weekday(date), language, false) + ", " +
           localized_month_name(date.month, language) + " " + std::to_string(date.day);
}

} // namespace beijing_clock
