#include "game/descriptor_15_image.h"
#include "game/combat_draw_commands.h"

u32 func_001CE114(s32 size, u32 width, s32 height);
typedef struct {
    void *data;
    s16 x, y;
    u8 field08[0x1C];
} Slot1CE;

extern Slot1CE *D_801B80C0;

void func_001D37EC(void)
{
    Slot1CE *slots = D_801B80C0;
    SizeCE *image = slots[15].data;

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_001CE114(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001CF3AC(image, slots[15].x, slots[15].y);
}

static void func_001D3938(u8 alpha)
{
    if (alpha != 0) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xFA000000, alpha);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
