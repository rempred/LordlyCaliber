#include "game/cold_boot_071280.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 mode;
    u8 pad[0x22];
    u8 *texture;
} TextureState;
extern u8 *D_801951AC;
extern void D_8017C4B4(int);
extern void D_80179034(void *, int, int);
extern void func_00075300(s32, s32, s32);
extern u8 D_801A2524[];
extern u8 D_801939D1;
extern u16 D_800E79B0[];
extern u8 func_0004f2e4(u8, s32);

void func_00075f78(Panel *panel, s32 slot)
{
    s32 x = panel->field2C;
    s32 y, text_width, column;
    u8 *cursor;

    if (D_801939D1 == 0) {
        x -= 6;
    }
    column = 0;
    y = panel->field30;
    D_8017C4B4(((s16 *)((u32)panel + (u32)slot * 2))[12]);
    D_80179034(D_801951AC + 0x5C, x + 16, y + 4);
    cursor = D_801951AC + 0x5C;
    text_width = 0;
    for (; column < D_801951AC[0x75]; column++) {
        s32 width = func_0004f2e4(*cursor, 0);
        if (width == 11) {
            cursor += 2;
        } else {
            cursor++;
        }
        text_width += width;
    }
    D_80179034(D_801A2524, (x + 16) + text_width, y + 8);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x00008000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((TextureState *)D_801951AC)->texture + 0x40);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)((TextureState *)D_801951AC)->texture + 0x3A0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C01C);
    if (((TextureState *)D_801951AC)->mode == 2) {
        func_00075300(panel->field2C + 8, panel->field38 + (((D_800E79B0[0] >> 1) & 1) - 3), 0);
        func_00075300(panel->field34 - 16, (panel->field38 - 3) + (D_800E79B0[0] & 1), 1);
    }
}
