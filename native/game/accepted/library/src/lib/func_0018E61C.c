#include "game/scenario_188b60.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/icon_coordinate.h"
#include "game/rect_0015f964.h"

extern u8 D_8021B4E2, D_8021B4E3;
extern s32 D_80214F4C;
extern s16 D_8021B5E6, D_8021B5E8, D_8021B5EA[], D_8021B5EC;
extern u8 D_8021B5C8[], D_8021B4B0[], D_80211530[], D_80212920[], D_80212898[];
extern void *D_801ED3F4, *D_801ED3F8, *D_801ED3FC, *D_801ED400;
extern void func_000523b4(s32 fade);
extern void func_0004ef34(void *text, s32 x, s32 y);
extern void func_001524F4(s32 x0, s32 y0, s32 x1, s32 y1);
extern void func_001551C0(s32 fade);
extern void func_00050604(void);
extern void func_00050614(void);
extern void func_00152448(u32 palette);
extern void func_000577a0(s32 x, s32 y);

void func_0018E61C(Panel *panel, s32 slot)
{
    s16 *scroll;
    s32 pulse;
    s32 x, y, row, selected, step;
    u8 count;
    s32 row_y, cursor_y;
    if (((Panel *)((u32)(slot * 2) + (u32)panel))->field18 == 0) return;
    x = panel->field2C;
    y = panel->field30;
    pulse = D_8021B4E2;
    if ((pulse & 0x7F) >= 31) {
        D_8021B4E2 = (D_8021B4E2 & 0x80) ^ 0x80;
    }
    D_8021B4E2++;
    if (D_8021B4E2 & 0x80) D_8021B4E3 += 2;
    else D_8021B4E3 -= 2;
    D_80214F4C++;
    D_80214F4C %= 8;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(((Panel *)((u32)(slot * 2) + (u32)panel))->field18);
    count = D_8021B5EC + 1 >= 5 ? 4 : D_8021B5EC + 1;
    {
        Panel *active_panel;

        if (D_8021B5E6 == D_8021B5EC) {
            func_0004ef34(D_801ED3FC, x + 8, y + 6);
            func_0004ef34(D_801ED400, x + 8, y + 21);
        } else {
            func_0004ef34(D_801ED3F4, x + 8, y + 6);
            func_0004ef34(D_801ED3F8, x + 8, y + 21);
        }
        row = 0;
        if (row < count) {
            active_panel = ((Panel *)((u32)(slot * 2) + (u32)panel));
            /* KMC barrier: preserves callee-saved allocation for scroll and count. */
            do { scroll = &D_8021B5E8; } while (0);
            cursor_y = 37;
            for (; row < count; row++) {
                row_y = row * 15 + 34;
                selected = row + scroll[0];
                if (scroll[-1] == selected) {
                    func_0015F964(panel->field2C, panel->field34,
                                  (s32)((u32)y + row_y) + 4, (s32)((u32)y + row_y) + 19,
                                  D_8021B4E3);
                    func_001551C0(active_panel->field18);
                    func_00050604();
                    func_00152448((u32)D_80211530);
                }
                if (selected == scroll[2]) {
                    func_0004ef34(D_8021B4B0, x + 38, (s32)((u32)y + row_y) + 4);
                } else {
                    func_0004ef34(g_player_character_records[D_801971F2[D_8021B5C8[selected]].members[0]].record.name,
                                  x + 14, (s32)((u32)y + row_y) + 4);
                }
                func_00050614();
                if (selected == D_8021B5EC) {
                    COMBAT_DRAW_PAIR(0xE7000000, 0x0);
                    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80212920);
                    COMBAT_DRAW_PAIR(0xE8000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0x0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
                    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80212898);
                    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
                    COMBAT_DRAW_PAIR(0xE6000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
                    COMBAT_DRAW_PAIR(0xE7000000, 0x0);
                    COMBAT_DRAW_PAIR(0xF5400200, 0x0);
                    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
                    func_00151F40(x + 14, (s32)((u32)y + row_y) + 4, 19);
                }
                if (D_8021B5E6 == selected) {
                    s32 phase = D_80214F4C;
                    step = phase >= 4 ? 7 - phase : phase;
                    func_001524F4(panel->field2C - 16, *(s32 *)((u8 *)panel + 0x80),
                                  panel->field34, *(s32 *)((u8 *)panel + 0x88));
                    func_000577a0(x + step - 12, y + cursor_y + 4);
                }
                cursor_y += 15;
            }
        }
    }
    func_001524F4(0, 0, 320, 240);
    if (D_8021B5EA[0] <= D_8021B5EC) {
        func_000535d0(panel, D_8021B5E8, D_8021B5EA[0], D_8021B5EC,
                      panel->field34 - 4, panel->field30 + 34, panel->field38 - 12);
    }
}
