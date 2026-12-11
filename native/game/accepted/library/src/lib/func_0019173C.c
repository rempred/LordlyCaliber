#include "game/scenario_18f100_panels.h"
#include "game/combat_draw_commands.h"
#include "common/bcopy.h"

extern u8 *D_80186FC4[];
extern u8 D_8021B200[], D_8021B208[], D_8021B1E4;
extern s32 D_8021B2C4, D_8021B2C0;
extern void memset_00023780(void *buffer, int bytes);
extern void func_000523b4(s32 fade);
extern void func_0004fe04(u8 *text);
extern void func_0004ef34(void *text, s32 x, s32 y);
extern void func_001551C0(s32 fade);
extern void func_000577a0(s32 x, s32 y);

#define DRAW_LABEL(index, offset) { \
    label_y = y + offset; \
    memset_00023780(text, sizeof(text)); \
    memcpy(D_80186FC4[index], text, 20); \
    if (D_8021B2C4 == index) func_0004fe04(D_8021B200); \
    func_0004ef34(text, label_x, label_y); \
    if (D_8021B2C4 == index) func_0004fe04(D_8021B208); \
}
#define RECT_COORD(v) ((u32)(s32)((float)(v) * 4.0f) & 0xFFF)
#define EDGE(offset) (*(s32 *)((u8 *)panel + (offset)))

static __inline__ s32 row_offset(s32 row, s32 inset)
{
    return row * 15 + inset;
}

typedef struct { u8 header[0x7C]; s32 left; } ClipBounds;

void func_0019173C(Panel *panel, s32 page)
{
    u8 text[256];
    s32 left_edge, x, y, selected_y, label_x, label_y;
    CombatDrawCommand *scissor;
    if (!((s16 *)((u8 *)panel + 0x18))[page]) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    label_x = x + 32;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(((s16 *)((u8 *)panel + 0x18))[page]);
    selected_y = y + row_offset(D_8021B2C4, 6);
    func_0015F964(x, x + 110, selected_y, selected_y + 14, 0);
    func_001551C0(((s16 *)((u8 *)panel + 0x18))[page]);
    DRAW_LABEL(0, 6);
    DRAW_LABEL(1, 21);
    DRAW_LABEL(2, 36);
    DRAW_LABEL(3, 51);
    {
        CombatDrawCommand *sync = g_display_list_cursor;
        label_y = y + 6;
        sync->first = 0xE7000000;
        sync->second = 0;
        g_display_list_cursor = sync + 1;
        left_edge = ((ClipBounds *)panel)->left;
        scissor = g_display_list_cursor++;
        left_edge -= 10;
    }
    scissor->first = 0xED000000 | ((left_edge >= 0 ? RECT_COORD(left_edge) : 0) << 12)
                    | (EDGE(0x80) - 8 >= 0 ? RECT_COORD(EDGE(0x80) - 8) : 0);
    scissor->second = ((EDGE(0x84) == 320 ? 319 * 4 : RECT_COORD(EDGE(0x84))) << 12)
                    | (EDGE(0x88) == 240 ? 239 * 4 : RECT_COORD(EDGE(0x88)));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000577a0(x + (D_8021B1E4 & 15) - 9, label_y + D_8021B2C4 * 15 + 2);
    if (D_8021B1E4 & 0xF0) {
        ++D_8021B1E4;
        if ((D_8021B1E4 & 15) >= 5) D_8021B1E4 &= 15;
    } else {
        --D_8021B1E4;
        if (!(D_8021B1E4 & 15)) D_8021B1E4 |= 0xF0;
    }
    func_00191BCC(x + 4, y - 4, panel);
    func_00191DAC(x + 14, y + row_offset(D_8021B2C0, 5));
}
