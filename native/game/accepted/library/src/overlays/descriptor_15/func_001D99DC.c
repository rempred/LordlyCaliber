#include "game/descriptor_15_animation.h"
#include "game/dispatch_view.h"
#include "game/descriptor_15_image_state.h"

void guMtxF2L(float matrix[4][4], void *fixed);


s32 func_001D99DC(Descriptor15Slot *slot)
{
    if (slot->transform->scale != 0.0f) {
        guMtxF2L(slot->transform->matrix, D_801969B0);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        if (D_801B848C->field110C == 0) {
            COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_801B8488 + slot->index * 0x1000));
            COMBAT_DRAW_PAIR(0xF5180000, 0x07014050);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x00014050);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
            COMBAT_DRAW_PAIR(0xF2000000 | COMBAT_DRAW_FIELD(slot->left * 4, 12, 12)
                             | COMBAT_DRAW_FIELD(slot->top * 4, 0, 12),
                             COMBAT_DRAW_FIELD(slot->right * 4, 12, 12)
                             | COMBAT_DRAW_FIELD(slot->bottom * 4, 0, 12));
            slot->top = (slot->top + 1) & 31;
            slot->bottom = slot->top + 31;
            slot->left = (slot->left + 1) & 31;
            slot->right = slot->left + 31;
        } else {
            COMBAT_DRAW_PAIR(0xFD180000, (u32)(D_801B8488 + slot->index * 0x1000));
            COMBAT_DRAW_PAIR(0xF5180000, 0x07094250);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x00094250);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
        }
        if (slot->resource != 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDB060038, (u32)slot->resource - 0x80000000u);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xDE000000, 0x0E000000);
        }
        COMBAT_DRAW_PAIR(0xD8380002, 0x40);
        D_801969B0++;
    }
    return 0;
}
