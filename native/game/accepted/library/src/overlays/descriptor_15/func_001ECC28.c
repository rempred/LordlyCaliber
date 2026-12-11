#include "game/descriptor_15_palette.h"

extern u16 D_801B990C[];
extern s16 D_801B990A;

void func_001ECC28(void)
{
    u8 *state = D_801B989C;
    SizeCE *image = *(SizeCE **)(state + 0xe0);
    u16 *palette = *(u16 **)(state + 0xe4);
    NumberPosition *position = (NumberPosition *)(state + 0xe8);
    s16 digits;
    s16 place;
    s16 value;
    s16 offset;
    if (!(position->flags & 1)) return;
    if (D_801B990A++ >= 3) {
        D_801B990A = 0;
        rotate_palette(palette, 9, 15);
    }
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | position->alpha);
    digits = 1;
    value = position->number;
    while (value >= 10) {
        value /= 10;
        digits++;
    }
    offset = digits * 16;
    for (; digits > 0; digits--) {
        value = position->number;
        for (place = 1; place < digits; place++) value /= 10;
        value %= 10;
        if (value > 0) value--;
        else value = 9;
        func_001CEE8C(image, value * 16, 0, 16, 16, position->x - offset, position->y);
        offset -= D_801B990C[value];
    }
}
