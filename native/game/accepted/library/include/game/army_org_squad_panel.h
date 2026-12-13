#ifndef GAME_ARMY_ORG_SQUAD_PANEL_H
#define GAME_ARMY_ORG_SQUAD_PANEL_H

#include "game/army_org_panel_draw.h"

extern u8 D_060047A0[], D_801EE868[];
void func_000C0EDC(ArmyOrgSquad *squad, s32 column, s32 *marker, s32 *first,
                    s32 *second, s32 *previous_first, s32 *previous_second, s32 *capacity);
void army_org_load_difference_palette(s32 difference);
void army_org_draw_horizontal_divider(s32 left, s32 y, s32 right);
void army_org_draw_legion_formation_marker(s32 x, s32 y, u16 formation, s32 selected);
void army_org_draw_squad_movement_icon(u8 marker, s32 x, s32 y);

static inline void load_squad_numbers(void)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
}

static inline void draw_squad_column_labels(s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x7E0, ARMY_ORG_PANEL_ASSETS->image + 0x5748, 32, 40, 2);
    army_org_draw_panel_icon(x + 2, y + 13, 0x7B);
    army_org_draw_panel_icon(x + 2, y + 23, 0x7C);
    army_org_draw_panel_icon(x + 20, y + 13, 0x81);
    army_org_draw_panel_icon(x + 20, y + 23, 0x81);
    army_org_draw_panel_icon(x + 26, y + 3, 0x7D);
    army_org_draw_panel_icon(x + 60, y + 3, 0x80);
    army_org_draw_panel_icon(x + 94, y + 3, 0x7E);
    army_org_draw_panel_icon(x + 128, y + 3, 0x7F);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x80, ARMY_ORG_PANEL_ASSETS->image + 0x5D0, 16, 12, 2);
    army_org_draw_panel_icon(x + 76, y + 41, 0x4F);
}

static inline void draw_squad_bottom(s32 x, s32 y, ArmyOrgWindow *window)
{
    army_org_panel_reset_scissor();
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x860, ARMY_ORG_PANEL_ASSETS->image + 0x5B08, 16, 8, 6);
    army_org_draw_horizontal_divider(x - 4, y + 32, window->current[2] + 4);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x800, ARMY_ORG_PANEL_ASSETS->image + 0x59C8, 64, 8, 2);
    army_org_draw_panel_icon(x + 8, y - 6, 0x71);
}
#endif
