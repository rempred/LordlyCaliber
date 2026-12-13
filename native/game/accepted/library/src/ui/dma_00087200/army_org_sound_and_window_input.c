/*
 * Army organization menu sound routing and window confirmation.
 * ArmyOrgWindowList starts at workspace offset 0x650. Callers pass a
 * single ArmyOrgWindow here, with type at offset 0xEA in that window.
 * The four effect IDs and the confirm input bit are independent controls.
 */
#include "game/army_org_list_cursor.h"
#include "game/army_org_window.h"
#include "game/sound_channel_services.h"

extern u16 D_801EF7B0[];
extern u8 g_func_0015DF10_default[];
extern u8 g_func_0015DF10_match[];

/* === Sound routing === */
/*
 * Send effect unchanged to D_800EA604 once. The four listed IDs select
 * g_func_0015DF10_default. Every other ID selects g_func_0015DF10_match.
 */
void army_org_play_sound_effect(s32 effect)
{
    u32 i;
    void *table;
    /* The search has a fixed length and uses no sentinel. */
    for (i = 0; i < 4; i++) {
        if (effect == D_801EF7B0[i]) {
            table = g_func_0015DF10_default;
            D_800EA604(table, effect);
            return;
        }
    }
    table = g_func_0015DF10_match;
    D_800EA604(table, effect);
}

/* === Window confirmation === */
/*
 * Return zero for missing data or a nonzero window type. Otherwise return
 * the confirm bit as 0 or 1 without consuming the input.
 */
s32 army_org_is_window_confirm_pressed(u8 *data)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)data;
    s32 enabled = 0;

    if (window != 0 && window->type == 0) {
        /* D_800E8100 is unsigned and 16 bits wide, so only mask 0x8000 survives. */
        enabled = D_800E8100 >> 15;
    }
    return enabled;
}
