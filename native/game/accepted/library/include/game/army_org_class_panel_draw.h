#ifndef OB64_GAME_ARMY_ORG_CLASS_PANEL_DRAW_H
#define OB64_GAME_ARMY_ORG_CLASS_PANEL_DRAW_H

#include "game/army_org_menu_panel.h"

/* The ninth animation step is the high byte of the first palette offset. */
typedef union {
    struct {
        u8 steps[8];
        u16 offsets[8];
        u16 panel_offset;
        u16 padding;
    } palettes;
    u8 animation[9];
} ArmyOrgPanelPalettes;

extern ArmyOrgPanelPalettes data_000dadd0;
extern u8 D_060047A0[];

void army_org_load_8bit_panel_texture(void *palette, void *image, u16 width, u16 height);
void army_org_draw_class_sprite_icon(u8 class_id, s32 x, s32 y);

static inline void load_panel_numbers(void)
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
static inline void clip_class_window(ArmyOrgWindow *window, s32 inset)
{
    CombatDrawCommand *clip;
    u32 left, fields, right, bottom_right;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    clip = g_display_list_cursor++;
    left = window->current[0] >= 0
        ? COMBAT_DRAW_FIELD((s32)(window->current[0] * 4.0f), 12, 12) | 0xED000000
        : 0xED000000;
    fields = left;
    if (window->current[1] >= 0)
        fields |= COMBAT_DRAW_FIELD((s32)(window->current[1] * 4.0f), 0, 12);
    clip->first = fields;
    right = window->current[2] == 320
        ? 0x4FC000 : COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12);
    if (window->current[3] - inset != 240)
        bottom_right = right | COMBAT_DRAW_FIELD((s32)((window->current[3] - inset) * 4.0f), 0, 12);
    else
        bottom_right = right | 0x3BC;
    clip->second = bottom_right;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static inline void load_class_labels(u8 *state)
{
    army_org_load_4bit_panel_texture((u8 *)((u32 *)state)[0x64 / 4],
                  (u8 *)((u32 *)state)[0x64 / 4] + 0x2E0, 48, 32, 2);
}

static inline void reset_class_scissor_and_load_labels(void)
{
    CombatDrawCommand *commands = g_display_list_cursor;
    u8 *state = g_army_org_workspace;

    commands[0].first = 0xE7000000;
    commands[0].second = 0;
    g_display_list_cursor = commands + 1;
    commands[1].first = 0xED000000;
    commands[1].second = 0x4FC3BC;
    g_display_list_cursor = commands + 2;
    commands[2].first = 0xE7000000;
    commands[2].second = 0;
    g_display_list_cursor = commands + 3;
    load_class_labels(state);
}
#endif
