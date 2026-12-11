#include "game/ovl16_list.h"

extern s32 g_player_goth[];
extern u8 *D_8022D100;
extern u8 *D_8022D104;
extern u8 *D_8022D120;
extern u8 D_8022C9D8[][64];

void func_0027EC18(Obj27 *object)
{
    s32 funds;
    Panel *panel;
    s32 x;
    s32 y;

    funds = g_player_goth[0];
    OVL16_GFX(0xDE000000, (u32)D_8022CAB8);
    panel = object->w20;
    x = panel->field2C;
    y = panel->field30;
    if (panel->field18 != 0) {
        func_0027D050(D_8022C9D8, D_8022D120, 80, 17, 2);
        func_0027D68C(x + 8, y + 8, funds, 7);
        OVL16_GFX(0xFD100000, (u32)(D_8022D104 + 0x320));
        OVL16_GFX(0xE8000000, 0);
        OVL16_GFX(0xF5000100, 0x07000000);
        OVL16_GFX(0xE6000000, 0);
        OVL16_GFX(0xF0000000, 0x0703C000);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xFD500000, (u32)(D_8022D100 + 0x2828));
        OVL16_GFX(0xF5500000, 0x07000000);
        OVL16_GFX(0xE6000000, 0);
        OVL16_GFX(0xF3000000, 0x0717F2AB);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xF5400600, 0);
        OVL16_GFX(0xF2000000, 0x000BC07C);
        func_0027D30C(x + 60, y + 10, 12);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xED000000, 0x004FC3BC);
        OVL16_GFX(0xE7000000, 0);
        if (object->w20->field18 > 64) {
            func_0027D30C(x + 8, y - 6, 13);
            func_0027D30C(x + 32, y - 6, 14);
        }
    }
}
