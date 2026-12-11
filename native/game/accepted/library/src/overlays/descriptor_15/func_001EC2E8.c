#include "game/descriptor_15_palette.h"

extern s16 D_801B9900;

void func_001EC2E8(void)
{
    u8 *state = D_801B989C;
    SizeCE *image = *(SizeCE **)(state + 0x18);
    u16 *palette = *(u16 **)(state + 0x1c);
    PalettePosition *position = (PalettePosition *)(state + 0x20);
    if (!(position->flags & 1)) return;
    if (D_801B9900++ >= 3) {
        D_801B9900 = 0;
        rotate_palette(palette, 9, 15);
    }
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    func_001CEE8C(image, 0, 0, image->w, image->h, position->x, position->y);
}
