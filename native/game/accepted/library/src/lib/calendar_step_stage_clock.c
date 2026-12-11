typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef struct {
    u16 hours;
    u8 minutes;
    u8 seconds;
} Clock420;
typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;
extern Clock420 g_stage_clock_hour;
extern u8 g_calendar_date[];
extern u8 D_80196A34;
extern u8 D_80196A35;
s32 calendar_increment_day(Date420 *d);
static inline u8 calendar_increment_clock_second(Clock420 *c, u8 mode) {
    if (++c->seconds == 60) {
        c->minutes++;
        c->seconds = 0;
        if (c->minutes == 60) {
            c->hours++;
            c->minutes = 0;
            if (mode == 1) {
                if (c->hours == 24) {
                    c->hours = 0;
                    return 1;
                }
            } else if (c->hours == 0xFFFE) {
                c->hours--;
            }
        }
    }
    return 0;
}
s32 calendar_increment_day(Date420 *d);
void calendar_step_stage_clock(void) {
    u8 *t = &D_80196A35;
    if (++*t >= D_80196A34) {
        *t = 0;
        if (calendar_increment_clock_second(&g_stage_clock_hour, 1) == 1) {
            calendar_increment_day((Date420 *)g_calendar_date);
        }
    }
}
