#include "game/scenario_19c760.h"
#include "game/rect_0015f964.h"
#include "game/scenario_loader_draw.h"

extern s16 D_8021B4E0[];
#define D_8021B4E2 D_8021B4E0[1]
#define D_8021B4E4 D_8021B4E0[2]
#define D_8021B4E6 D_8021B4E0[3]
extern u8 *D_8021B4DC;
extern s32 D_80214F4C;
extern u8 D_8021B3A0, D_8021B3A1, D_80211530[];
#include "game/scenario_item_views.h"
extern void func_001551C0(s32 fade);
extern void func_000577a0(s32 x, s32 y);
extern void func_00050604(void);
extern void func_00050614(void);

#define NEGATIVE(v) ((v) < 0 ? (v) : 0)
#define CLIP_STEP(v) ((s16)((v) * 4) * 8)

static __inline__ s32 row_top(s32 y, s32 start, s32 row) { return y + (start + row * 15); }

void func_0019F830(Panel *panel, s32 page)
{
    s32 x, y, row, entry, offset;
    u8 count;
    if (!PANEL_ALPHA(panel, page)) return;
    x = panel->field2C;
    y = panel->field30;
    if ((s8)(D_8021B3A0 & 127) >= 31)
        D_8021B3A0 = (D_8021B3A0 & 128) ^ 128;
    ++D_8021B3A0;
    if (D_8021B3A0 & 128) D_8021B3A1 += 2;
    else D_8021B3A1 -= 2;
    ++D_80214F4C;
    D_80214F4C %= 8;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    count = D_8021B4E6 + 1 >= 6 ? 5 : D_8021B4E6 + 1;
    for (row = 0; row < count; ++row) {
        entry = row + D_8021B4E2;
        if (D_8021B4E0[0] == entry) {
            func_0015F964(panel->field2C, panel->field34,
                          row_top(y, 4, row) + 4, row_top(y, 4, row) + 19, D_8021B3A1);
            func_001551C0(PANEL_ALPHA(panel, page));
            func_00050604();
            func_00152448((u32)D_80211530);
        }
        func_0004ef34(g_player_character_records[D_801971F2[D_8021B4DC[entry]].members[0]].name,
                      x + 14, row_top(y, 4, row) + 4);
        func_00050614();
        if (D_8021B4E0[0] == entry) {
            offset = D_80214F4C < 4 ? D_80214F4C : 7 - D_80214F4C;
            func_001524F4(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34, PANEL_RECT(panel, 3));
            func_000577a0(x + offset - 12, row_top(y, 7, row) + 4);
        }
    }
    func_001524F4(panel->field2C - 8, panel->field30 - 8, panel->field34 + 4, panel->field38 + 4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    func_001520E0(D_801F36C0 + 0x800, D_801F0B90 + 0x59C8, 64, 8, 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(x + 45), 12, 12)) | COMBAT_DRAW_FIELD(CLIP_PIXEL(y + 5), 0, 12),
                     XY_WORD(CLIP_PIXEL(x + 20), CLIP_PIXEL(y - 3)));
    COMBAT_DRAW_PAIR(0xE1000000,
                     COMBAT_DRAW_FIELD(((s16)((x + 20) * 4) < 0 ? -NEGATIVE(CLIP_STEP(x + 20)) : 0), 16, 16) |
                     COMBAT_DRAW_FIELD(((y - 3) * 4 < 0 ? -NEGATIVE(CLIP_STEP(y - 3)) : 0), 0, 16));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_8021B4E4 <= D_8021B4E6)
        func_000535d0(panel, D_8021B4E2, D_8021B4E4, D_8021B4E6,
                      panel->field34 - 4, panel->field30 + 4, panel->field38 - 12);
}
