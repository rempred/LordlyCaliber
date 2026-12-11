#include "game/scenario_loader_draw.h"

extern void *D_801BA550;
extern u8 *D_801BA554;
extern s32 *D_801BA558;
extern u8 D_80187030, D_801B8734[], D_801B8760[], D_801B8780[], D_801B87A0[];
extern s8 D_801B87C0[], D_801B87D4[];
extern char D_801B8630[];
s32 sprintf(char *destination, const char *format, ...);
void func_001DAAB0(s32 x, s32 y);
void func_000577a0(s32 x, s32 y);
u16 func_0004f3c8(s8 *text);
void func_0004f2ac(u8 *text, s32 x, s32 y);
void func_00050604(void);
void func_00050614(void);

typedef struct {
    s32 playing, active, selected, top, count, visible, shade;
} ListState;

#define STATE ((ListState *)D_801BA550)
#define SYNC_LIST() COMBAT_DRAW_PAIR(0xE7000000, 0)

#define ROW_PALETTE(colors) { \
    { \
        CombatDrawCommand *image = g_display_list_cursor++; \
        image->second = (u32)(colors); \
        image->first = 0xFD100000; \
    } \
    { \
        CombatDrawCommand *sync = g_display_list_cursor++; \
        sync->second = 0; \
        sync->first = 0xE8000000; \
    } \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    SYNC_LIST(); \
    SYNC_LIST(); \
}

#define DRAW_ROW(colors, inset, panel_ptr, row_y) { \
    ROW_PALETTE(colors); \
    { \
        s32 x = (panel_ptr)->field2C, top_y = (panel_ptr)->field30; \
        func_0004f2ac(D_801B8734, x + (inset), top_y + (row_y)); \
    } \
}

static inline void shade_rect(Panel *panel)
{
    SYNC_LIST();
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 128);
    SYNC_LIST();
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((panel->field34 + 4) * 8, 12, 12)) |
                         COMBAT_DRAW_FIELD(panel->field38 * 8, 0, 12),
                     XY_WORD((panel->field2C - 4) * 8, panel->field30 * 8));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    SYNC_LIST();
    SYNC_LIST();
}

void func_001DAECC(Panel *panel, s32 index)
{
    s32 row, y;
    s32 top;

    {
        s32 base_y = panel->field30;
        s32 left = panel->field2C;
        s32 selected = STATE->selected;
        s32 first = STATE->top;
        s32 right = panel->field34;
        top = base_y + 6 + (selected - first) * 16;
        SYNC_LIST();
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        COMBAT_DRAW_PAIR(0xFA000000, 0x1236FF90);
        SYNC_LIST();
        {
            CombatDrawCommand *rect;
            u32 right_bits = COMBAT_DRAW_FIELD(right * 8, 12, 12);
            u32 bottom_bits = (u32)((top * 4 + 64) * 2) & 0xFFF;
            rect = g_display_list_cursor++;
            rect->first = (0xE4000000 | right_bits) | bottom_bits;
            rect->second = XY_WORD(left * 8, top * 8);
        }
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        SYNC_LIST();
        SYNC_LIST();
    }
    func_000523b4(PANEL_ALPHA(panel, index));
    {
        u8 *track = D_801BA554;
        s32 *frame = (s32 *)(track + 4);
        s32 delta;
        s32 x = panel->field2C + 3, y = top + 2;
        if (!*track || (delta = D_801B87C0[*frame]) == -1) {
            delta = 0;
            *frame = 0;
        }
        func_000577a0(x + delta, y);
    }
    {
        u8 *track = D_801BA554;
        s32 *frame = (s32 *)(track + 4);
        s32 delta;
        s32 x = panel->field34 - 25, y = top + 2;
        if (!*track || (delta = D_801B87D4[(*frame)++]) == -1) {
            delta = 0;
            *frame = 0;
        }
        func_001DAAB0(x - delta, y);
    }
    func_00050604();
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    for (row = 0; row < STATE->visible; row++) {
        s32 item = STATE->top + row;
        s32 inset, other_inset;

        y = 6 + row * 16;
        if (!D_80187030) {
            if (item >= 11) item += 2;
        }
        sprintf((char *)D_801B8734, D_801B8630, item);
        inset = (256 - func_0004f3c8((s8 *)D_801B8734)) / 2;
        /* KMC carries the center offset separately on the other two palette paths. */
        other_inset = inset;
        if (STATE->playing == STATE->top + row) {
            DRAW_ROW(D_801B8760, inset, panel, y);
        } else if (STATE->selected == STATE->top + row) {
            DRAW_ROW(D_801B8780, other_inset, panel, y);
        } else {
            DRAW_ROW(D_801B87A0, other_inset, panel, y);
        }
        D_801BA558++;
    }
    func_00050614();
    SYNC_LIST();
    COMBAT_DRAW_PAIR(0xED000000, 0xA00780);
    SYNC_LIST();
    func_000535d0(panel, STATE->top, STATE->visible, STATE->count - 1,
                  panel->field34 - 3, panel->field30 + 4, panel->field38 - 12);
    if (STATE->shade) {
        *D_801BA554 = 0;
        shade_rect(panel);
    }
}
