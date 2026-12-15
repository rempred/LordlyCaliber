/*
 * Reset the poses of a battle actor's three primary children to state zero.
 * Each child's Panel1F pose starts at offset 0x44.
 */
#include "game/battle_panel_record.h"

void func_0021EAA0(u8 **o) {
    u32 i;
    for (i = 0; i < 3; i++) {
        battle_pose_reset_state((Panel1F *)(o[i] + 0x44), 0);
    }
}
