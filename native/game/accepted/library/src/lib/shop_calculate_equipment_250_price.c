/*
 * Calculate the shop price for equipment 250. The first date tested is
 * year 251, month 4, day 2. Each missed day adds 20 to the starting price
 * of 30000, up to 60000.
 */
#include "game/shop_price_interface.h"

typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;

extern u16 g_calendar_date;
extern u8 D_80196A32;
extern u8 D_80196A33;
/* The accepted shop-overlay call target maps to calendar_increment_day at this live address. */
extern s32 calendar_increment_day(Date420 *date);

u32 func_0019BD14(void)
{
    s32 year = g_calendar_date;
    s32 month = D_80196A32;
    s32 day = D_80196A33;
    s32 elapsed = 0;
    Date420 date;
    s32 increment;
    s32 price;

    date.year = 0xFB;
    date.month = 4;
    date.day = 1;
    do {
        calendar_increment_day(&date);
        if (year == date.year && month == date.month && day == date.day) {
            break;
        }
        elapsed++;
    } while (elapsed < 9999);

    increment = elapsed * 20;
    price = 60000;
    if (increment < 30001) {
        price = increment + 30000;
    }
    return price;
}
