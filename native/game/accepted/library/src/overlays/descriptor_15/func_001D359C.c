#include "game/descriptor_15_image_slots.h"
#include "game/descriptor_15_slot_state.h"
#include "game/combat_draw_commands.h"

u32 func_001CE114(s32 size, u32 width, s32 height);
extern u8 D_800E9C11;

static inline void draw_rows(SizeCE *image, u8 *flags, const Descriptor15SlotState *state)
{
    s32 visible_row = 0;
    s32 row = 0;
    s32 y = 142;
    for (; row < 4; row++) {
        u32 red, green, blue;
        u16 height;
        if ((state->row.mode == 2) & (row == 1)) {
            continue;
        }
        if (row == 3 && D_800E9C11 != 0) {
            row = 4;
        }
        if (((*flags) >> visible_row) & 1) {
            red = green = blue = 255;
        } else {
            red = green = blue = 128;
        }
        COMBAT_DRAW_PAIR(0xFA000000, (red << 24) | (green << 16) | (blue << 8) | 255);
        height = image->h / 5;
        func_001CEE8C(image, 0, row * height, image->w, height, 130, y);
        visible_row++;
        y += 14;
    }
}

void func_001D359C(void)
{
    Descriptor15SceneSlot *slots = D_801B80C0;
    SizeCE *image = slots[14].data;
    u8 *flags = slots[14].state.bytes;
    const Descriptor15SlotState *state = &slots[15].state;

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_001CE114(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    draw_rows(image, flags, state);
}
