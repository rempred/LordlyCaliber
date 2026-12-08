#include "game/ovl09_draw.h"
#include "game/scenario_item_views.h"

extern u16 g_player_soldier_hp_table[];

u16 func_00152638(u8 member)
{
    /* Retail reserves an eight-byte leaf frame without accessing it. */
    u8 frame_padding[8];
    u16 step = D_80190F82.pool.maximum / 3U;
    s32 remaining = g_player_soldier_hp_table[member];
    u16 groups = 0;

    do {
        remaining -= step;
        groups++;
    } while ((remaining > 0) & (groups < 3U));
    if (groups > 3U) groups = 3;
    return groups;
}
