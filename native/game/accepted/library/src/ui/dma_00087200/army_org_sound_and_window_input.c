/*
 * Army organization menu sound routing and window confirmation.
 * ArmyOrgWindowList starts at workspace offset 0x650. Callers pass a
 * single ArmyOrgWindow here, with type at offset 0xEA in that window.
 * The four effect IDs and the confirm input bit are independent controls.
 */
#include "game/army_org_list_cursor.h"
#include "game/army_org_window.h"
#include "game/sound_channel_services.h"

extern const u16 D_801EF7B0[];
extern SoundChannel D_800EB240, D_800EB290;

/* === Sound routing === */
/*
 * Send effect unchanged to func_0003fb94 once. The four listed IDs select
 * D_800EB290. Every other ID selects D_800EB240.
 */
void army_org_play_sound_effect(s32 effect)
{
    u32 i;
    SoundChannel *table;
    /* The search has a fixed length and uses no sentinel. */
    for (i = 0; i < 4; i++) {
        if (effect == D_801EF7B0[i]) {
            table = &D_800EB290;
            func_0003fb94(table, effect);
            return;
        }
    }
    table = &D_800EB240;
    func_0003fb94(table, effect);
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
