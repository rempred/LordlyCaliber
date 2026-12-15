/*
 * Run calendar_step_stage_clock at the rate selected for the stage.
 * Tick battle option timers on hour changes, count days and set
 * the scheduled flags for stage 0x36.
 */
#include "common/types.h"
extern u8 D_800E9C13, D_8018F481, D_80196A2D;
extern u8 D_801F105A[], D_80196A34[];
extern s32 func_00131984(void);
extern void calendar_step_stage_clock(void), stage_tick_battle_attack_option_timers(void);
extern void func_0005c090(s32, s32);
extern s32 func_0005c110(s32);

void func_00105A6C(void)
{
    s32 steps, i;
    u8 rate, hour;
    u8 *clock;

    if (func_00131984()) {
        steps = 2;
        rate = 4;
    } else {
        steps = 20;
        rate = 1;
    }
    steps *= D_800E9C13 + 1;
    if (D_801F105A[0])
        steps /= 2;
    D_80196A34[0] = rate;
    i = 0;
    if (i < steps) {
        /* The hour and day bytes precede the rate byte in the clock record. */
        clock = (u8 *)((u32)D_80196A34 - 8);
        do {
            u8 old_hour, old_day;
            old_hour = clock[1];
            old_day = clock[7];
            calendar_step_stage_clock();
            if (old_hour != clock[1]) {
                stage_tick_battle_attack_option_timers();
                func_0005c090(26, 0);
            }
            if (old_day != clock[7]) {
                if (++D_801F105A[0x12] >= 100)
                    D_801F105A[0x12] = 99;
            }
            ++i;
        } while (i < steps);
    }
    if (!func_0005c110(26) && D_8018F481 == 0x36 && !func_0005c110(25)) {
        hour = D_80196A2D;
        if (hour == 3 || hour == 9 || hour == 15 || hour == 21) {
            func_0005c090(25, 1);
            func_0005c090(26, 1);
        }
    }
}
