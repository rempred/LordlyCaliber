/*
 * Draw one opening animation slot with its transform and color mode.
 * Bind the optional segment and resource before calling their display lists.
 */
#include "game/descriptor_15_animation.h"
#include "game/dispatch_view.h"

void guMtxF2L(float matrix[4][4], void *fixed);
void func_001D47F8(s32 index, float scale);

s32 func_001D4A68(Descriptor15Slot *slot)
{
    if (slot->transform->scale != 0.0f) {
        guMtxF2L(slot->transform->matrix, D_801969B0);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
        if (slot->field0C != 0) {
            func_001D47F8(slot->field0C, slot->transform->scale);
        }
        if (slot->segment != 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDB06003C, (u32)slot->segment - 0x80000000u);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)slot->display_list);
        }
        if (slot->resource != 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDB060038, (u32)slot->resource - 0x80000000u);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDE000000, 0x0E000000);
        }
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        D_801969B0++;
    }
    return 0;
}
