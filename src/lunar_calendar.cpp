#include "lunar_calendar.h"

#include "lunar_table.gen.h"

#include <chrono>
#include <optional>

namespace beijing_clock {
namespace {

using namespace std::chrono;

int solar_day_index(Date date) {
    const sys_days point = year{date.year} / month{date.month} / day{date.day};
    const sys_days epoch = year{lunar_data::kBaseYear} / January / 1;
    return int((point - epoch).count());
}

const char* month_names[] = {"正月", "二月", "三月", "四月", "五月", "六月",
                             "七月", "八月", "九月", "十月", "冬月", "腊月"};
const char* day_tens[] = {"初", "十", "廿", "三"};
const char* day_units[] = {"一", "二", "三", "四", "五", "六", "七", "八", "九", "十"};

std::string format_lunar_day(const LunarDate& date) {
    const unsigned d = date.day;
    if (d == 10) return "初十";
    if (d == 20) return "二十";
    if (d == 30) return "三十";
    if (d < 10) return std::string("初") + day_units[d - 1];
    if (d < 20) return std::string("十") + day_units[d - 11];
    return std::string("廿") + day_units[d - 21];
}

} // namespace

std::optional<LunarDate> lunar_date(Date solar) {
    const int index = solar_day_index(solar) - lunar_data::kEpochDayOffset;
    if (index < 0) return std::nullopt;
    int year_slot = 0;
    while (year_slot + 1 <= lunar_data::kEndYear - lunar_data::kBaseYear &&
           lunar_data::kYearStart[year_slot + 1] <= index) {
        ++year_slot;
    }
    int delta = index - lunar_data::kYearStart[year_slot];
    const int year = lunar_data::kBaseYear + year_slot;
    const unsigned char leap_month = lunar_data::kLeapMonth[year_slot];
    for (int month = 1; month <= 12; ++month) {
        const unsigned regular_len = lunar_data::kMonthDays[year_slot][month - 1];
        if (delta < static_cast<int>(regular_len)) return LunarDate{year, static_cast<unsigned>(month), false, static_cast<unsigned>(delta + 1)};
        delta -= static_cast<int>(regular_len);
        if (leap_month == month) {
            const unsigned leap_len = lunar_data::kLeapMonthDays[year_slot];
            if (delta < static_cast<int>(leap_len)) return LunarDate{year, static_cast<unsigned>(month), true, static_cast<unsigned>(delta + 1)};
            delta -= static_cast<int>(leap_len);
        }
    }
    return std::nullopt;
}

std::string lunar_month_name(const LunarDate& date) {
    if (date.month < 1 || date.month > 12) return {};
    std::string name = date.leap ? "闰" : "";
    name += month_names[date.month - 1];
    return name;
}

std::string lunar_day_name(const LunarDate& date) {
    return format_lunar_day(date);
}

std::string lunar_cell_text(const LunarDate& date) {
    if (date.day == 1) return lunar_month_name(date);
    return format_lunar_day(date);
}

std::optional<Festival> festival_for_date(Date solar) {
    if (solar.month == 1 && solar.day == 1) return Festival{"元旦节", "New Year's Day", true, false};
    if (solar.month == 5 && solar.day == 1) return Festival{"劳动节", "Labour Day", true, false};
    if (solar.month == 10 && solar.day == 1) return Festival{"国庆节", "National Day", true, false};

    const auto lunar = lunar_date(solar);
    if (!lunar) return std::nullopt;
    if (lunar->month == 1 && lunar->day == 1 && !lunar->leap) return Festival{"春节", "Spring Festival", true, true};
    if (lunar->month == 1 && lunar->day == 15 && !lunar->leap) return Festival{"元宵节", "Lantern Festival", false, true};
    if (lunar->month == 5 && lunar->day == 5 && !lunar->leap) return Festival{"端午节", "Dragon Boat Festival", false, true};
    if (lunar->month == 7 && lunar->day == 7 && !lunar->leap) return Festival{"七夕节", "Qixi Festival", false, true};
    if (lunar->month == 8 && lunar->day == 15 && !lunar->leap) return Festival{"中秋节", "Mid-Autumn Festival", false, true};
    if (lunar->month == 9 && lunar->day == 9 && !lunar->leap) return Festival{"重阳节", "Double Ninth Festival", false, true};
    if (lunar->month == 12 && lunar->day == 8 && !lunar->leap) return Festival{"腊八节", "Laba Festival", false, true};
    // 除夕：农历十二月（或闰十二月）的最后一天。
    if (!lunar->leap || lunar->month == 12) {
        const sys_days next_day = sys_days{year{solar.year} / month{solar.month} / day{solar.day}} + days{1};
        const year_month_day ymd{next_day};
        const auto next = lunar_date(Date{int(ymd.year()), unsigned(ymd.month()), unsigned(ymd.day())});
        if (next && next->month == 1 && next->day == 1 && !next->leap) return Festival{"除夕", "New Year's Eve", false, true};
    }
    return std::nullopt;
}

} // namespace beijing_clock
