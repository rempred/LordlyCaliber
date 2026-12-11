#include "game/story_event_entry.h"
typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;
extern Date420 g_calendar_date;
s32 calendar_increment_day(Date420 *date);
s32 calendar_decrement_day(Date420 *date);

void func_000491e0(s16 n) {
    s16 i;
    if (n >= 0) {
        func_00047ee0(0x43, 3);
        for (i = 0; i < n; i++) {
            calendar_increment_day(&g_calendar_date);
            func_00047ee0(0x43, 3);
        }
    } else {
        for (n++; n != 1; n++) {
            calendar_decrement_day(&g_calendar_date);
        }
    }
}
