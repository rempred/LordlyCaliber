/* Day/night pacing for func_0004271c. The export reserves its last four bytes
 * for a format tag, a subsecond accumulator and the night/day lengths. */
#include "game/clock420.h"
typedef struct { u16 year; u8 month, day; } Date;
typedef struct {
    Clock420 time;
    Date date;
    u8 speed, tick;
} Clock;
extern Clock g_stage_clock;
typedef struct { u8 phase, length[2]; } Pacing;
extern Pacing lc_clock_pacing;
extern u8 calendar_increment_clock_second(Clock420 *time, u8 mode);
extern int calendar_increment_day(Date *date);

void calendar_step_stage_clock(void) {
    unsigned int credit, length;
    if (++g_stage_clock.tick < g_stage_clock.speed)
        return;
    g_stage_clock.tick = 0;
    /* Legacy exported games could save 60..63 in the six-bit seconds field. */
    g_stage_clock.time.seconds = g_stage_clock.time.seconds < 60 ? g_stage_clock.time.seconds : 0;
    credit = lc_clock_pacing.phase + 60;
    length = lc_clock_pacing.length[(unsigned int)(g_stage_clock.time.hours - 6) < 12];
    while (credit >= length) {
        credit -= length;
        if (calendar_increment_clock_second(&g_stage_clock.time, 1))
            calendar_increment_day(&g_stage_clock.date);
    }
    lc_clock_pacing.phase = credit;
}
