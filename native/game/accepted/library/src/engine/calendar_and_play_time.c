/*
 * Campaign dates, the stage clock and elapsed play time
 *
 * Date420 uses one based months and days. D_80187010 supplies Gregorian lengths and
 * D_80187000 supplies game lengths. g_stage_clock_hour advances g_calendar_date at
 * midnight. The four bytes at D_80196A28 instead hold elapsed play time derived from
 * OS ticks.
 *
 * For a new era, change 1748 in calendar_is_leap_year and both conversions. For stage
 * speed, adjust the step count and D_80196A34 in func_00105A6C. For a new starting
 * date or chaos frame, edit both calendar_init_default_state and
 * calendar_init_state_with_flag_0x19, including the latter's final hour store.
 */

#include "common/types.h"
#include "game/clock420.h"
#include "game/cutscene_panel_timestamp.h"

typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;

typedef unsigned long long u64;

extern u8 D_80187010[], D_80187000[];
extern u8 D_80186FFF;
extern Clock420 g_stage_clock_hour;
extern Date420 g_calendar_date;
extern u8 D_80196A34;

extern u8 D_801936AD;
extern u8 D_80196A35;
extern u8 D_80196A36;

extern u8 D_80196A28[];
extern u8 D_80196A32;
extern u8 D_80196A33;
extern u16 D_80193678;
extern u8 D_8019367A;
extern u8 D_8019367B;
extern u8 D_801936A7;
extern u8 g_chaos_frame;
extern u8 D_801936AA;
extern u8 D_801936AC;
extern u8 D_80196AA4;
extern TimeStamp D_80197810[];
/* The clock starts with its 16-bit hour field. */
extern u16 D_80196A2C_hours;
extern u8 g_stage_clock_minute, D_80196A2F;

void bzero(void *p, s32 n);
void *func_0002CD70(void *destination, int value, unsigned int count);
void event_flag_set(int flag, int value);
void func_00025120(u64 ticks);
u64 func_00025090(void);

static void calendar_reset_play_time(void *p);

/* === Calendar conversion === */

/*
 * Return 1 for multiples of four except centuries not divisible by 400, else 0. Any
 * nonzero era converts a game year to a Gregorian year first, keeping 16 bits.
 */
inline s32 calendar_is_leap_year(u16 year, u8 era)
{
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

/*
 * Convert a Gregorian date in place. Subtract 1748 from the year and preserve the day
 * number within that year. Both directions assume valid dates and sufficient table
 * entries.
 */
void calendar_gregorian_to_game_date(Date420 *date)
{
    u8 extra_day = 0;
    s16 days = date->day - 1;
    u8 month;
    if (calendar_is_leap_year(date->year, 0) == 1)
        extra_day = 1;
    date->year -= 1748;
    /* Count completed Gregorian months from day zero. Index 1 receives the leap day. */
    for (month = 0; month < date->month - 1; ++month) {
        days += D_80187010[month];
        if (month == 1 && extra_day == 1) ++days;
    }
    /*
     * Subtract game months until the remainder goes negative. Restore that last
     * month, including its leap day at index 2, to get the day within it.
     */
    for (month = 0; ; ++month) {
        days -= D_80187000[month];
        if (month == 2 && extra_day == 1) --days;
        if (days < 0) {
            if (month == 2 && extra_day == 1) ++days;
            days += D_80187000[month];
            break;
        }
    }
    date->month = month + 1;
    date->day = days + 1;
}

/*
 * Convert a game date in place to year plus 1748, keeping the same zero based day of
 * the year. Both year stores use the width of Date420.year.
 */
void calendar_game_to_gregorian_date(Date420 *date)
{
    u8 extra_day = 0;
    s16 days = date->day - 1;
    u8 month;
    if (calendar_is_leap_year(date->year, 1) == 1)
        extra_day = 1;
    date->year += 1748;
    /* Game month 3 contributes its extra day only after the whole month has elapsed. */
    for (month = 0; month < date->month - 1; ++month) {
        days += D_80187000[month];
        if (month == 2 && extra_day == 1) ++days;
    }
    /*
     * Find the Gregorian month containing this day, counting the extra day in
     * February.
     */
    for (month = 0; ; ++month) {
        days -= D_80187010[month];
        if (month == 1 && extra_day == 1) --days;
        if (days < 0) {
            if (month == 1 && extra_day == 1) ++days;
            days += D_80187010[month];
            break;
        }
    }
    date->month = month + 1;
    date->day = days + 1;
}

/* === Clock carries and date boundaries === */

/*
 * Add one second to clock. Return 1 only for midnight in mode 1. All other paths
 * return 0, including the hour limit in other modes. Carries use exact equality.
 */
inline u8 calendar_increment_clock_second(Clock420 *clock, u8 mode)
{
    if (++clock->seconds == 60) {
        clock->minutes++;
        clock->seconds = 0;
        if (clock->minutes == 60) {
            clock->hours++;
            clock->minutes = 0;
            if (mode == 1) {
                if (clock->hours == 24) {
                    clock->hours = 0;
                    return 1;
                }
            } else if (clock->hours == 0xFFFE) {
                /*
                 * Keep 0xFFFD hours after the carry, with minutes and seconds already
                 * reset.
                 */
                clock->hours--;
            }
        }
    }
    return 0;
}

/*
 * Advance a game date by one day unless it is exactly year 999, month 15, day 25.
 * Return 0 in either case. Month 3 gets the leap day.
 */
s32 calendar_increment_day(Date420 *date)
{
    s32 leap = 0;
    u16 previous_year;
    if (date->day == 25) {
        if (date->month == 15 && date->year == 999) {
            return 0;
        }
    }
    if (date->month == 3 && calendar_is_leap_year(date->year, 1) == 1) {
        leap = 1;
    }
    /* D_80186FFF is one byte before the game table, so month 1 reads entry 0. */
    if (++date->day > leap + (&D_80186FFF)[date->month]) {
        date->day = 1;
        if (++date->month >= 16) {
            date->month = 1;
            previous_year = date->year;
            /*
             * Undo only the year change. Rolling over from 998 still resets month and
             * day to 1.
             */
            if ((date->year = previous_year + 1) == 999) {
                date->year = previous_year;
            }
        }
    }
    return 0;
}

/*
 * Step the supplied game date back one day and return 0. Borrowing before month 1
 * selects month 15 and decrements the unsigned year without a lower bound.
 */
s32 calendar_decrement_day(Date420 *date)
{
    s32 leap = 0;
    /*
     * Test the starting month. A borrow from month 4 lands on the last day of month
     * 3.
     */
    if (date->month == 4 && calendar_is_leap_year(date->year, 1) == 1) {
        leap = 1;
    }
    if (--date->day == 0) {
        if (--date->month == 0) {
            date->month = 15;
            date->year--;
        }
        date->day = (&D_80186FFF)[date->month] + leap;
    }
    return 0;
}

/* Empty entry point with no clock or date effects. */
void func_00042714(void)
{
}

/*
 * Count one stage tick. At the threshold, discard the tick count and advance one
 * second. Only a midnight carry advances the date.
 */
void calendar_step_stage_clock(void)
{
    u8 *ticks = &D_80196A35;
    /*
     * For a fixed positive threshold r, r calls from zero advance one second. Zero
     * advances on every call.
     */
    if (++*ticks >= D_80196A34) {
        *ticks = 0;
        if (calendar_increment_clock_second(&g_stage_clock_hour, 1) == 1) {
            calendar_increment_day(&g_calendar_date);
        }
    }
}

/* === Campaign initialization === */

/*
 * Reset elapsed time, start year 251 on month 4, day 1 at 06:00:00 and seed chaos
 * frame at 50. Both initializers clear D_80196A36 but leave the stage tick
 * accumulator D_80196A35 alone.
 */
void calendar_init_default_state(void)
{
    u16 *p;
    calendar_reset_play_time(D_80196A28);
    p = &D_80193678;
    g_calendar_date.year = 0xFB;
    D_80196A36 = 0;
    D_80196A32 = 4;
    D_80196A33 = 1;
    g_stage_clock_hour.hours = 6;
    g_stage_clock_hour.minutes = 0;
    g_stage_clock_hour.seconds = 0;
    /* Clear the 0x3A byte block before writing its defaults, including event state. */
    bzero(p, 0x3A);
    D_801936AA = 7;
    g_chaos_frame = 50;
    D_801936A7 = 0;
    /* This second date at 0x80193678 starts at year 249, month 1, day 1. */
    *p = 0xF9;
    D_8019367A = 1;
    D_8019367B = 1;
    D_801936AD = 4;
    D_801936AC = 2;
    D_80196AA4 = 2;
    /* 121 six byte timestamps fill 0x2D6 bytes. An ID of 0xFF marks an unused row. */
    func_0002CD70(D_80197810, 0xFF, 0x2D6);
}

/*
 * Initialize the same dates, play time, chaos frame and timestamp slots, then set
 * event flag 0x19 and start at 07:00:00.
 */
void calendar_init_state_with_flag_0x19(void)
{
    calendar_reset_play_time(D_80196A28);
    g_calendar_date.year = 0xFB;
    D_80196A36 = 0;
    D_80196A32 = 4;
    D_80196A33 = 1;
    D_80196A2C_hours = 6;
    g_stage_clock_minute = 0;
    D_80196A2F = 0;
    bzero(&D_80193678, 0x3A);
    D_801936AA = 7;
    g_chaos_frame = 50;
    D_80193678 = 0xF9;
    D_801936A7 = 0;
    D_8019367A = 1;
    D_8019367B = 1;
    D_801936AD = 4;
    D_801936AC = 2;
    D_80196AA4 = 2;
    func_0002CD70(D_80197810, 0xFF, 0x2D6);
    /* Apply the flag after clearing the block and override the earlier hour of 6. */
    event_flag_set(0x19, 1);
    D_80196A2C_hours = 7;
}

/* === Elapsed play time === */

/* Set the OS tick count to zero and clear the four byte clock at p. */
static void calendar_reset_play_time(void *p)
{
    func_00025120(0);
    bzero(p, 4);
}

/*
 * Write whole elapsed hours, minutes and seconds to clock. At 100 hours or more, hold
 * all three fields at 99:59:59.
 */
void calendar_read_play_time(Clock420 *clock)
{
    /*
     * Integer division drops the partial second before splitting the time into
     * fields.
     */
    u64 elapsed = func_00025090() / 46875000;
    clock->seconds = elapsed % 60;
    clock->minutes = elapsed / 60 % 60;
    elapsed /= 3600;
    if (elapsed < 100) {
        clock->hours = elapsed;
    } else {
        clock->hours = 99;
        clock->seconds = 59;
        clock->minutes = 59;
    }
}

/*
 * Restore OS time from the Clock420 at value. Convert hours and minutes to seconds
 * before multiplying by 46875000 ticks per second. The read cap does not apply here.
 */
void func_00042b2c(void *value)
{
    Clock420 *time = value;
    u64 seconds = (u64)time->hours * 3600 + (u64)time->minutes * 60 + (u64)time->seconds;
    func_00025120(seconds * 46875000);
}
