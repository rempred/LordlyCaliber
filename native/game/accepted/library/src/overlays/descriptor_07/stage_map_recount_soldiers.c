/*
 * Count soldiers in active player squads from g_player_soldier_hp_table.
 * Add the reserve and trim it when the stored total would exceed 200.
 */
#include "game/scenario_item_views.h"

extern u8 D_801971F1[][25];
extern u16 g_player_soldier_hp_table[];
extern u8 D_80190F81[];

void func_00101CE0(void)
{
    s32 total = 0;
    s32 unit;
    u8 *row;
    u16 *pool;

    for (unit = 0, pool = g_player_soldier_hp_table; unit < 30; unit++) {
        row = D_801971F2[unit].members;
        if (D_801971F1[unit][0] & 1) {
            u8 *member = row;
            u8 *end = member + 5;

            do {
                s32 id = *member;
                if (id >= 100) {
                    s32 count = 0;
                    s32 step = (u16)(pool[99] / 3U);
                    s32 remaining = pool[id];
                    while (remaining > 0) {
                        remaining -= step;
                        count++;
                    }
                    {
                        s32 capped = 3;
                        if (count < 4) {
                            capped = count;
                        }
                        total += capped;
                    }
                }
                member++;
            } while ((s32)member < (s32)end);
        }
    }
    {
        u8 *cursor = D_80190F81;
        u8 available = *cursor;
        u8 combined = available + total;
        if (combined > 200) {
            combined = 200;
            available = (s8)200 - total;
            /* Keep the write on both paths, as in the retail delay slot. */
            *cursor = available;
        } else {
            *cursor = available;
        }
        /* The total byte precedes the separately named reserve byte. */
        *(u8 *)((u32)cursor - 1) = combined;
    }
}
