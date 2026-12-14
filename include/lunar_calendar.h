#pragma once

#include "calendar_core.h"

#include <optional>
#include <string>

namespace beijing_clock {

struct LunarDate {
    int year{};
    unsigned month{};
    bool leap{};
    unsigned day{};
};

std::optional<LunarDate> lunar_date(Date solar);
std::string lunar_month_name(const LunarDate& date);
std::string lunar_day_name(const LunarDate& date);
// 日历格用短文本：初一显示月名（如“冬月”），其余显示日名（如“廿五”）。
std::string lunar_cell_text(const LunarDate& date);

struct Festival {
    std::string name_zh;
    std::string name_en;
    bool statutory{};
    bool lunar_based{};
};

std::optional<Festival> festival_for_date(Date solar);

} // namespace beijing_clock
