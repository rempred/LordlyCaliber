#include "game/stage_map_lighting.h"

typedef unsigned char u8;
extern unsigned short g_stage_clock_hour;
extern u8 g_stage_clock_minute, D_80196A33;
extern u8 D_801F0E09, D_801F0E0B;
typedef struct { u8 value; } ClockByte;
extern struct { ClockByte hour, minute, other_hour, other_minute; } gStageMapClock;
extern u8 D_8018F550, D_8018F551, D_8018F552;
extern u8 D_8018F553, D_8018F554, D_8018F555, D_8018F556;
extern int D_8018F548, D_8018F54C;
void stage_update_day_night_class_forms(int);
int func_00131984(void);
void func_0005c090(int, int);

#define SET_LIGHT(r, g, b, distance, intensity) { \
    D_8018F550 = (r); \
    D_8018F551 = (g); \
    D_8018F552 = (b); \
    D_8018F54C = (distance); \
    D_8018F548 = 640; \
    D_8018F553 = 255; \
    D_8018F554 = 255; \
    D_8018F555 = 255; \
    D_8018F556 = (intensity); \
}

void stage_map_update_time_of_day_lighting(int update_flags)
{
    unsigned short *clock_hour = &g_stage_clock_hour;
    int hour, minute, elapsed;
    if (gStageMapClock.hour.value != *clock_hour) {
        if (*clock_hour == 6) {
            if (update_flags)
                stage_update_day_night_class_forms(1);
        } else if (*clock_hour == 18) {
            if (update_flags) {
                stage_update_day_night_class_forms(0);
                if (func_00131984())
                    func_0005c090(0x25, 1);
            }
        } else if (update_flags && func_00131984()) {
            switch (*clock_hour) {
            case 13: func_0005c090(0x25, 1); break;
            case 16: func_0005c090(0x25, 1); break;
            case 18: func_0005c090(0x25, 1); break;
            default: func_0005c090(0x25, 0); break;
            }
        }
    }
    minute = g_stage_clock_minute;
    D_801F0E0B = minute;
    gStageMapClock.hour.value = g_stage_clock_hour;
    hour = gStageMapClock.hour.value;
    D_801F0E09 = D_80196A33;
    if ((unsigned)hour < 4) {
        SET_LIGHT(30, 30, 80, 200, 200 - hour * 2);
    } else if ((unsigned)hour < 7) {
        elapsed = minute + (hour - 4) * 60;
        SET_LIGHT(30 + elapsed * 40 / 180, 30 + elapsed / 9, 80 - elapsed / 6,
                  200, 200 - hour * 2);
    } else if ((unsigned)hour < 9) {
        elapsed = minute + (hour - 7) * 60;
        SET_LIGHT(70, 50, 50, 200 - elapsed * 100 / 120, 200 - hour * 2);
    } else if ((unsigned)hour < 12) {
        elapsed = minute + (hour - 9) * 60;
        SET_LIGHT(70 + elapsed / 6, 50 + elapsed / 6, 50 + elapsed / 6,
                  (180 - elapsed) * 100 / 180, 200 - hour * 2);
    } else if ((unsigned)hour < 20) {
        elapsed = minute + (hour - 12) * 60;
        SET_LIGHT(100 - elapsed * 50 / 480, 80, 80, elapsed * 150 / 480, 178 + (hour - 12) * 2);
    } else {
        elapsed = minute + (hour - 20) * 60;
        SET_LIGHT(50 - elapsed / 12, 80 - elapsed * 50 / 240, 80,
                  150 + elapsed * 50 / 240, 154 + hour * 2);
    }
}
