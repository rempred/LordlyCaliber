#include "game/scenario_1a9290.h"
#include "game/scenario_loader_draw.h"
#include "game/scenario_item_views.h"
#include "game/rect_0015f964.h"
#include "game/map_unit.h"

extern void *D_801ED41C, *D_801ED420;
extern u8 D_8021E3C3, D_8021E198[], D_8021E3BD, D_80211530[], D_8021E248[];
extern s16 D_8021E3B0;
extern u8 g_scenario_character_records[][52];
extern u32 D_8021E194;
extern s32 D_80214F4C, D_801F0DE0, D_801F3658, D_8021E3B8, D_8021E3B4;
extern void func_001551C0(s32 alpha), func_00050604(void), func_00050614(void);
extern void func_000577a0(s32 x, s32 y), func_0015F694(s32 x, s32 y);
extern void func_0004cb6c(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t, s32 tile);

#define CURSOR_FROM_SCROLL(p) ((ScenarioCursor *)((u8 *)(p) - 2))

void func_001ACB98(Panel *panel, s32 page)
{
    const s16 *scroll;
    s32 x, y, i, row, step;
    u8 visible;
    s32 row_y, arrow_y, right;
    MapUnit *unit;
    if (!PANEL_ALPHA(panel, page)) return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if (D_8021E3C3) {
        func_0004ef34(D_801ED41C, x + 8, y + 6);
        func_0004ef34(D_801ED420, x + 8, y + 21);
        visible = D_8021E3B0 + 1 >= 6 ? 5 : D_8021E3B0 + 1;
        {
            Panel *active_panel;
            i = 0;
            if (i < visible) {
                scroll = &D_8021E3AA.field02;
                active_panel = (Panel *)((u32)(page * 2) + (u32)panel);
                for (; i < visible; i++) {
                    row_y = i * 15 + 34;
                    arrow_y = i * 15 + 37;
                    row = i + CURSOR_FROM_SCROLL(scroll)->field02;
                    x = panel->field2C;
                    if ((s16)CURSOR_FROM_SCROLL(scroll)->field08 == row) x += 4;
                    if (CURSOR_FROM_SCROLL(scroll)->field00 == row) {
                        func_0015F964(panel->field2C, panel->field34,
                            (s32)((u32)y + row_y) + 4, (s32)((u32)y + row_y) + 19, D_8021E3BD);
                        func_001551C0(active_panel->field18);
                        func_00050604();
                        func_00152448((u32)D_80211530);
                    }
                    func_0004ef34(g_scenario_character_records[D_801971F2[D_8021E198[row]].members[0]],
                        x + 14, (s32)((u32)y + row_y) + 4);
                    func_00050614();
                    if (CURSOR_FROM_SCROLL(scroll)->field00 == row) {
                        if (D_8021E194 == 8) {
                            s32 blink = D_80214F4C;
                            step = blink < 4 ? blink : 7 - blink;
                        } else step = 0;
                        func_001524F4(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34, PANEL_RECT(panel, 3));
                        func_000577a0(x + step - 12, (s32)((u32)y + arrow_y) + 4);
                    }
                }
            }
        }
        func_001524F4(0, 0, 320, 240);
        {
            s16 page_end, last;
            page_end = D_8021E3AA.field04;
            last = D_8021E3AA.field06;
            if (page_end <= last) {
                func_000535d0(panel, (u8)D_8021E3AA.field02, (u8)page_end, (u8)last,
                                      panel->field34 - 4, panel->field30 + 24, panel->field38 - 12);
            }
        }
        if (D_8021E194 == 0x2000 && D_801F0DE0 != 2) {
            y = panel->field30;
            func_0015F694(panel->field2C + 210, y);
        }
    } else {
        s16 slot = D_8021E3AA.field00;
        u32 member;
        s32 position;
        member = D_801971F2[D_801F3658].members[slot];
        position = D_801971F2[D_8021E3B4].positions[slot];
        if (D_8021E3B8 != position) goto empty_member;
        member = (u8)member;
        if ((u8)member < 100U) {
            func_0004ef34(&g_player_character_records[member], x + 22, y + 4);
            if (D_8021E3AA.field00 == 0) {
                s32 left, top, bottom;
                s32 flag;
                unit = g_map_unit_ptrs[D_801F3658];
                left = x + 5;
                D_8018F480 = 1;
                COMBAT_DRAW_PAIR(0xE3001001, 0);
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
                COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100C00, 0x00080200);
                top = y + 8;
                COMBAT_DRAW_PAIR(0xF2000000, 0x0005C020);
                flag = unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR;
                right = x + 12;
                if (flag) right = x + 14;
                bottom = y + 16;
                func_0004cb6c(left, top, right, bottom, flag ? 8 : 0, 0, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        } else {
        empty_member:
            func_0004ef34(D_8021E248, x + 22, y + 7);
        }
    }
}
