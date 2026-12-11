#include "game/descriptor_15_tasks.h"
#include "game/descriptor_15_image.h"
#include "game/combat_draw_commands.h"

u32 func_001CE114(s32 size, u32 width, s32 height);
void func_001CEE8C(SizeCE *image, s32 left, s32 top, s32 width, s32 height, s32 x, s32 y);

void func_001E1C50(s32 kind, s32 x, s32 y)
{
    struct Descriptor15TaskSlot *slot;
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFC129A25, 0xFF37FFFF);
    slot = &D_801B94B8->slots[kind - 3];
    image = slot->data;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_001CE114(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001CEE8C(image, 0, 0, image->w, image->h, x, y);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
