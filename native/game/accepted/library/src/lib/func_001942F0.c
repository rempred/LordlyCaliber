#include "game/scenario_18f100_panels.h"
#include "game/scenario_loader_draw.h"

extern s16 D_8021B318[];
#define D_8021B31A D_8021B318[1]
#define D_8021B31C D_8021B318[2]
#define D_8021B31E D_8021B318[3]
extern u8 *D_8021B314;
extern s32 D_80214F4C;
extern u8 D_8021B1FD, D_8021B1FE, D_8021B1F0[], D_80211530[];
#include "game/scenario_item_views.h"
extern void func_001551C0(s32 fade);
extern void func_000577a0(s32 x, s32 y);
extern void func_00050604(void);
extern void func_00050614(void);

static __inline__ s32 row_top(s32 y, s32 start, s32 row) { return y + (start + row * 15); }

void func_001942F0(Panel *panel, s32 page)
{
    s32 x, y, row, entry, offset;
    u8 count;
    if (!PANEL_ALPHA(panel, page)) return;
    x = panel->field2C;
    y = panel->field30;
    if ((s8)(D_8021B1FD & 127) >= 31)
        D_8021B1FD = (D_8021B1FD & 128) ^ 128;
    ++D_8021B1FD;
    if (D_8021B1FD & 128) D_8021B1FE += 2;
    else D_8021B1FE -= 2;
    ++D_80214F4C;
    D_80214F4C %= 8;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    count = D_8021B31E + 1 >= 4 ? 3 : D_8021B31E + 1;
    func_0004ef34(D_8021B1F0, x + 8, y + 14);
    for (row = 0; row < count; ++row) {
        entry = row + D_8021B31A;
        if (D_8021B318[0] == entry) {
            func_0015F964(panel->field2C, panel->field34,
                          row_top(y, 34, row) + 4, row_top(y, 34, row) + 19, D_8021B1FE);
            func_001551C0(PANEL_ALPHA(panel, page));
            func_00050604();
            func_00152448((u32)D_80211530);
        }
        func_0004ef34(g_player_character_records[D_801971F2[D_8021B314[entry]].members[0]].name,
                      x + 14, row_top(y, 34, row) + 4);
        func_00050614();
        if (D_8021B318[0] == entry) {
            offset = D_80214F4C < 4 ? D_80214F4C : 7 - D_80214F4C;
            func_001524F4(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34, PANEL_RECT(panel, 3));
            func_000577a0(x + offset - 12, row_top(y, 37, row) + 4);
        }
    }
    func_001524F4(0, 0, 320, 240);
    if (D_8021B31C <= D_8021B31E)
        func_000535d0(panel, D_8021B31A, D_8021B31C, D_8021B31E,
                      panel->field34 - 4, panel->field30 + 34, panel->field38 - 12);
}
