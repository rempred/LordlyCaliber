#include "game/scenario_19c760.h"
#include "game/scenario_loader_draw.h"

extern Panel *D_8021B448[], *D_8021B44C;
extern s32 D_801F3658, D_8021B468[][8];
extern u8 D_8021B45C, D_8021B4D8, D_80197208[][25];
extern u8 D_80210298[], D_80210258[], D_802102B8[], D_80213648[], D_802102D8[], D_80210348[];
extern s32 func_001A2500(u8 index);
extern u32 func_0014F300(s32 index);

#define QUARTER(p) ((s32)((u32)(p) << 2))
#define TEX_DELTA(p) ((s16)QUARTER(p) * 8)
#define CLIPPED(p) (TEX_DELTA(p) < 0 ? TEX_DELTA(p) : 0)
#define TEX_FIXED(p) ((u32)(p) << 5)
#define TEXTURED_RECT(x0, y0, x1, y1, s, t)                                                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        {                                                                                                    \
            CombatDrawCommand *rectangle = g_display_list_cursor++;                                                     \
            rectangle->first = (0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(x1), 12, 12)) |                    \
                               COMBAT_DRAW_FIELD(CLIP_PIXEL(y1), 0, 12);                                     \
            rectangle->second = XY_WORD(CLIP_PIXEL(x0), CLIP_PIXEL(y0));                                     \
        }                                                                                                    \
        COMBAT_DRAW_PAIR(                                                                                    \
            0xE1000000, COMBAT_DRAW_FIELD(TEX_FIXED(s) - ((s16)QUARTER(x0) < 0 ? CLIPPED(x0) : 0), 16, 16) | \
                            COMBAT_DRAW_FIELD(TEX_FIXED(t) - (QUARTER(y0) < 0 ? CLIPPED(y0) : 0), 0, 16));   \
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }

void func_0019D64C(Panel *panel, s32 page)
{
    s32 x, y, group, column, current, previous;
    s32 *comparison;
    u8 *base;
    u8 side;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if (panel == D_8021B448[0]) {
        group = D_8021B45C;
        side = 0;
    } else if (panel == D_8021B44C) {
        group = D_801F3658;
        side = 1;
    } else {
        group = D_8021B45C;
        side = 0;
    }
    func_0015394C();
    base = (u8 *)&D_8021B468;
    comparison = (s32 *)(base + side * sizeof(D_8021B468[0]));
    for (column = 0; column < 4; column++, comparison++) {
        previous = comparison[0];
        current = func_001A215C(group, column);
        if (previous < current)
            func_00152448((u32)D_80210298);
        else if (previous > current)
            func_00152448((u32)D_802102B8);
        else
            func_00152448((u32)D_80210258);
        if (current > 9999)
            current = 9999;
        func_00151318(x + (34 + 36 * column), y + 15, current, -4);
        previous = comparison[4];
        current = func_001A2500(group);
        if (previous < current)
            func_00152448((u32)D_80210298);
        else if (previous > current)
            func_00152448((u32)D_802102B8);
        else
            func_00152448((u32)D_80210258);
        if (current > 9999)
            current = 9999;
        func_00151318(x + (34 + 36 * column), y + 27, current, -4);
    }
    column = (u16)func_0014F300((u8)D_801F3658);
    if (D_8021B4D8 < column)
        func_00152448((u32)(side ? D_80210298 : D_802102B8));
    else if (column < D_8021B4D8)
        func_00152448((u32)(side ? D_802102B8 : D_80210298));
    else
        func_00152448((u32)D_80210258);
    column = (u16)func_0014F300((u8)group);
    func_00151318(column == 10 ? x + 62 : x + 57, y + 48, column, -2);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    func_001520E0(D_801F36C0 + 0x80, D_801F0B90 + 0x5D0, 16, 12, 2);
    func_00151F40(x + 90, y + 45, 0x49);
    if (D_80197208[group][0] - 1 != 255) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        func_001520E0(D_802102D8, D_80210348, 64, 36, 2);
        TEXTURED_RECT(x + 112, y + 45, x + 129, y + 57, ((D_80197208[group][0] - 1) % 3) * 17,
                      ((D_80197208[group][0] - 1) / 3) * 12);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    func_001520E0(D_801F36C0 + 0x2E0, D_801F0B90 + 0x27A8, 16, 8, 2);
    func_00151F40(x + 43, y + 47, 0x47);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80210258);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    func_001520E0(D_801F36C0 + 0x3A0, D_801F0B90 + 0x2F48, 32, 48, 2);
    func_00151F40(x + 30, y + 15, 0x26);
    func_00151F40(x + 30, y + 27, 0x26);
    func_00151F40(x + 56, y + 48, 0x26);
    func_00151F40(x + 104, y + 48, 0x26);
    func_001520E0(D_801F36C0 + 0x300, D_801F0B90 + 0x27E8, 16, 8, 4);
    TEXTURED_RECT(x, y + 38, panel->field34, y + 43, 15, 0);
    func_001524F4(panel->field2C - 8, panel->field30 - 8, panel->field34 + 4, panel->field38 + 4);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_001520E0(D_801F36C0 + 0x7E0, D_801F0B90 + 0x5748, 32, 40, 2);
    func_00151F40(x + 10, y + 14, 0x7A);
    func_00151F40(x + 10, y + 26, 0x7B);
    func_00151F40(x + 34, y + 4, 0x7C);
    func_00151F40(x + 75, y + 4, 0x7F);
    func_00151F40(x + 109, y + 4, 0x7D);
    func_00151F40(x + 148, y + 4, 0x7E);
    func_001520E0(D_801F36C0 + 0x800, D_801F0B90 + 0x59C8, 64, 8, 2);
    func_00151F40(x + 10, y - 6, 0x79);
}
