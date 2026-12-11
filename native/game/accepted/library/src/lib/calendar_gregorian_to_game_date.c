#include "common/types.h"

typedef struct { u16 year; u8 month, day; } CalendarDate;
extern u8 D_80187010[], D_80187000[];

static inline s32 is_leap_year(u16 year, u8 era) {
    s32 leap;
    if (era) {
        year += 1748;
    }
    leap = 0;
    if ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) {
        leap = 1;
    }
    return leap;
}

void calendar_gregorian_to_game_date(CalendarDate *date)
{
    u8 extra_day = 0;
    s16 days = date->day - 1;
    u8 month;
    if (is_leap_year(date->year, 0) == 1)
        extra_day = 1;
    date->year -= 1748;
    for (month = 0; month < date->month - 1; ++month) {
        days += D_80187010[month];
        if ((month == 1) && extra_day == 1) ++days;
    }
    for (month = 0; ; ++month) {
        days -= D_80187000[month];
        if ((month == 2) && extra_day == 1) --days;
        if (days < 0) {
            if ((month == 2) && extra_day == 1) ++days;
            days += D_80187000[month];
            break;
        }
    }
    date->month = month + 1;
    date->day = days + 1;
}
