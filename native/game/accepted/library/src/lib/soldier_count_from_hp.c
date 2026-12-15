/*
 * Count Soldiers for sprites and roster checks using the chosen side's HP.
 * Subtract one third of the reference HP per Soldier and cap the count at three.
 */
#include "game/scenario_item_views.h"

extern u16 D_801953F2;
extern u16 g_player_soldier_hp_table[];
extern u16 D_8019532C[];
s32 func_00040FF4(u8 alternate, u8 target)
{
    u16 step;
    s16 remaining;
    s16 count;
    if (alternate) {
        step = D_801953F2 / 3U;
        remaining = D_8019532C[target];
    } else {
        step = D_80190F82.entries[0] / 3U;
        remaining = g_player_soldier_hp_table[target];
    }
    count = 0;
    while (remaining > 0) { remaining -= step; count++; }
    if (count >= 4) count = 3;
    return (u8)count;
}
