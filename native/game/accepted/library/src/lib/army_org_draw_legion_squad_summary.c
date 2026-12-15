/*
 * Draw a legion slot's squad number, leader name and movement icon.
 * Show the formation marker even when the saved slot is empty.
 */
#include "game/army_org_squad_panel.h"
#include "game/character_record.h"

void func_0004ef34(void *text, s32 x, s32 y);
u16 army_org_find_squad_slot_in_legion(u16 squad);
void army_org_draw_movement_type_icon(u8 index, s32 x, s32 y);

typedef struct {
    u8 pad_000[0x18C];
    u16 squad;
    u16 legion;
    u8 pad_190[0x19E - 0x190];
    u16 saved_legion_slot;
    u8 pad_1A0[0x1BD4 - 0x1A0];
    s32 action;
} SquadPanelMenu;

#define SQUAD_PANEL ((SquadPanelMenu *)g_army_org_workspace)

/* The callback layer indexes the current and alternate window alpha values. */
typedef struct {
    u8 pad_00[ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)];
    s16 alpha[2];
} WindowLayers;

void func_000A0DAC(s32 unused, s32 window_address, u8 layer)
{
    s16 alpha = ((WindowLayers *)window_address)->alpha[layer];
    s32 x;
    s32 y;
    s32 squad;
    s32 action;

    x = ((ArmyOrgWindow *)window_address)->current[0];
    y = ((ArmyOrgWindow *)window_address)->current[1];
    if (alpha == 0) {
        return;
    }
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    {
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFC119623;
        command->second = 0xFF2FFFFF;
        action = SQUAD_PANEL->action;
        g_display_list_cursor = command + 1;
    }
    if (action == 18) {
        squad = ARMY_ORG_WORKSPACE->legions[SQUAD_PANEL->legion].squads[SQUAD_PANEL->saved_legion_slot];
    } else {
        squad = SQUAD_PANEL->squad;
    }
    load_squad_numbers();
    if (squad >= 0x80) {
        army_org_draw_empty_panel_overlay(x, y + 4, ((WindowLayers *)window_address)->alpha[layer], 0);
        army_org_draw_legion_formation_marker(x + 0x6E, y + 4,
            ARMY_ORG_WORKSPACE->legions[SQUAD_PANEL->legion].field_07, SQUAD_PANEL->saved_legion_slot);
        return;
    }
    army_org_draw_panel_icon(x + 4, y + 4, 4);
    army_org_draw_panel_icon(x + 0x17, y + 4, 0);
    army_org_draw_signed_digits(x + 0x2C, y + 4, ARMY_ORG_WORKSPACE->squads[squad].number, 2);
    army_org_draw_movement_type_icon(ARMY_ORG_WORKSPACE->squads[squad].field_1D, x + 0x5A, y + 0x20);
    if (ARMY_ORG_WORKSPACE->squads[squad].legion != 0xFF) {
        u16 legion_slot = army_org_find_squad_slot_in_legion(squad);
        army_org_draw_legion_formation_marker(x + 0x6E, y + 4,
            ARMY_ORG_WORKSPACE->legions[ARMY_ORG_WORKSPACE->squads[squad].legion].field_07, legion_slot);
    }
    func_0004ef34(g_player_character_records[ARMY_ORG_WORKSPACE->squads[squad].members[
                      ARMY_ORG_WORKSPACE->squads[squad].leader]].record.name, x + 4, y + 0xC);
}
