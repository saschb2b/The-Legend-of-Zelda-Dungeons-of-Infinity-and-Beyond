// Dates: the days since the 30th of December 1899, the time of the day behind the point. All of them are local times.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

constexpr int kDay = 86400;  // seconds
constexpr int k1970 = 25569;  // the first day of the year 1970, from where whole seconds are counted here

struct Date {
    int year, month, day;  // the 1st of January is 1 and 1
    int weekday;           // Sunday is 0
    int hour, minute, second;
};

// The days from the year 1970 to a day of today's calendar, which goes on before its beginning. For the formula a year begins in
// March, so that a leap day is the last one. A month above 12 belongs to the next year.
int day_number(int year, int month, int day) {
    year += (month - 1) / 12, month = (month - 1) % 12 + 1;
    if (month < 3) year--, month += 12;
    return 365 * year + year / 4 - year / 100 + year / 400 + (153 * (month - 3) + 2) / 5 + day - 719469;
}
int64_t to_seconds(int year, int month, int day, int hour, int minute, int second) {
    return int64_t{day_number(year, month, day)} * kDay + hour * 3600 + minute * 60 + second;
}

// GameMaker keeps whole seconds and adds a half, so that the last digits of a date never make it one second less.
double to_date(int64_t seconds) { return (static_cast<double>(seconds) + 0.5) / kDay + k1970; }
int64_t seconds_of(Call& call, int i) {
    constexpr double kLast = 2958465;  // the last day of the year 9999
    return static_cast<int64_t>(std::floor((std::min(std::max(0.0, call.real(i)), kLast) - k1970) * kDay));
}
Date date(Call& call, int i) {
    const int64_t since_1899 = seconds_of(call, i) + int64_t{k1970} * kDay;
    const int day = static_cast<int>(since_1899 / kDay), second = static_cast<int>(since_1899 % kDay);
    Date date = {1899 + day / 366, 1, 0, (day + 6) % 7, second / 3600, second / 60 % 60, second % 60};
    while (day_number(date.year + 1, 1, 1) + k1970 <= day) date.year++;
    while (day_number(date.year, date.month + 1, 1) + k1970 <= day) date.month++;
    date.day = day - k1970 - day_number(date.year, date.month, 1) + 1;
    return date;
}

int64_t local_seconds() {
    const std::time_t now = std::time(nullptr);
    const std::tm local = *std::localtime(&now);
    return to_seconds(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min, local.tm_sec);
}

Value date_current_datetime(Call& call) {
    const auto& time = call.engine().shared_time;
    return to_date(time.on() ? time.date + time.steps / 60 : local_seconds());
}
Value date_create_datetime(Call& call) {
    return to_date(to_seconds(call.whole(0), call.whole(1), call.whole(2), call.whole(3), call.whole(4), call.whole(5)));
}
Value date_inc_day(Call& call) { return to_date(seconds_of(call, 0) + int64_t{call.whole(1)} * kDay); }
Value date_day_span(Call& call) { return std::fabs(call.real(1) - call.real(0)); }

Value date_get_year(Call& call) { return date(call, 0).year; }
Value date_get_month(Call& call) { return date(call, 0).month; }
Value date_get_day(Call& call) { return date(call, 0).day; }
Value date_get_weekday(Call& call) { return date(call, 0).weekday; }
Value date_get_hour(Call& call) { return date(call, 0).hour; }

// The texts look like those of an English system, whatever the player's language is. The game only shows them.
Value date_datetime_string(Call& call) {
    const Date of = date(call, 0);
    constexpr const char* kDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char text[80];
    snprintf(text, sizeof text, "%s %s %2d %02d:%02d:%02d %d", kDays[of.weekday], kMonths[of.month - 1], of.day, of.hour, of.minute, of.second, of.year);
    return text;
}
Value date_date_string(Call& call) {
    const Date of = date(call, 0);
    char text[48];
    snprintf(text, sizeof text, "%02d/%02d/%02d", of.month, of.day, of.year % 100);
    return text;
}
Value date_time_string(Call& call) {
    const Date of = date(call, 0);
    char text[48];
    snprintf(text, sizeof text, "%02d:%02d:%02d", of.hour, of.minute, of.second);
    return text;
}

const Function date_functions[] = {
    {"date_current_datetime", 0, 0, date_current_datetime},
    {"date_create_datetime", 6, 6, date_create_datetime},
    {"date_inc_day", 2, 2, date_inc_day},
    {"date_day_span", 2, 2, date_day_span},
    {"date_get_year", 1, 1, date_get_year},
    {"date_get_month", 1, 1, date_get_month},
    {"date_get_day", 1, 1, date_get_day},
    {"date_get_weekday", 1, 1, date_get_weekday},
    {"date_get_hour", 1, 1, date_get_hour},
    {"date_datetime_string", 1, 1, date_datetime_string},
    {"date_date_string", 1, 1, date_date_string},
    {"date_time_string", 1, 1, date_time_string},
};

}  // namespace

void Engine::SharedTime::begin(int64_t microseconds) {
    start = microseconds;
    date = local_seconds();
    steps = 0;
}

void add_date_functions(Scripts& scripts) { scripts.add(date_functions); }

}  // namespace beyond
