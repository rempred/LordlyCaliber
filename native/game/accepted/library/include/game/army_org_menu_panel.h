#ifndef OB64_GAME_ARMY_ORG_MENU_PANEL_H
#define OB64_GAME_ARMY_ORG_MENU_PANEL_H

#include "game/army_org_panel_draw.h"
#include "game/army_org_menu_list.h"
#include "game/army_org_panel_border.h"

typedef struct {
    u8 offsets[21];
} ArmyOrgCursorOffsets;

typedef struct {
    s16 cursor;
    u16 first;
    u8 reserved[4];
    s16 alternate;
} PanelMenuSelection;

typedef struct {
    u16 field_00;
    u16 first;
    u16 visible;
    u16 last;
} PanelScrollRange;

void army_org_draw_sort_criterion_row(PanelBorderAssets *assets, PanelMenuSelection *selection, u8 list, s32 row, s32 x, s32 y);
void army_org_draw_list_scrollbar(ArmyOrgWindow *window, PanelScrollRange *range, s32 top, s32 bottom);
void army_org_draw_horizontal_divider(s32 left, s32 y, s32 right);
void func_00050604(void);
void func_00050614(void);
void func_0004ef34(void *text, s32 x, s32 y);
extern const ArmyOrgCursorOffsets D_801EF8E8;
extern u8 D_06000180[], D_06000080[], D_060047F0[], D_060059E8[];
extern const u8 D_801EEE48[];

static inline void load_highlight_palette(void)
{
    func_00050604();
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_06000080);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline void draw_menu_cursor(s32 left, s32 top)
{
    ArmyOrgCursorOffsets pattern;
    u8 *state;
    u8 step;
    s32 offset;

    pattern = D_801EF8E8;
    state = g_army_org_workspace;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
    step = state[0x60B];
    offset = pattern.offsets[step];
    state[0x60B] = step + 1;
    if (offset == 99) {
        offset = 0;
        g_army_org_workspace[0x60B] = 0;
    }
    army_org_draw_panel_icon(left + offset, top, 0x46);
}

#endif
