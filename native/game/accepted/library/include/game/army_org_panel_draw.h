#ifndef GAME_ARMY_ORG_PANEL_DRAW_H
#define GAME_ARMY_ORG_PANEL_DRAW_H

#include "game/army_org_window.h"
#include "game/army_org_draw_calls.h"
#include "game/combat_draw_commands.h"

typedef struct {
    CombatDrawCommand roster[16];
    CombatDrawCommand squad[4];
} ArmyOrgPanelLists;

extern const ArmyOrgPanelLists D_801EE7E8;

void army_org_draw_panel_icon_to_right_and_sync(s32 x, s32 y, s32 right, s32 index);
void army_org_draw_4x4_tile(s32 x, s32 y, u8 index);
void army_org_draw_blue_highlight(s32 left, s32 top, s32 right, s32 bottom, s32 alpha);
void army_org_draw_red_highlight(s32 left, s32 top, s32 right, s32 bottom, s32 alpha);
void army_org_draw_panel_border(s32 left, s32 top, s32 right, s32 bottom);
void army_org_draw_squad_item_icons(u16 squad_index, s32 x, s32 y);

typedef struct {
    u32 reserved;
    u8 *image;
    u8 *palette;
} ArmyOrgPanelAssets;

#define ARMY_ORG_PANEL_ASSETS ((ArmyOrgPanelAssets *)g_army_org_workspace)

static inline void army_org_panel_set_alpha(s32 alpha)
{
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 255) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
}

static inline void army_org_panel_reset_scissor(void)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

#endif
