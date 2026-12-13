#include "game/army_org_window.h"
#include "game/army_org_draw_calls.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"

extern u8 D_060047A0[];
void func_0004ef34(void *text, s32 x, s32 y);
u16 army_org_find_squad_slot_in_legion(u16 squad);
void army_org_draw_movement_type_icon(u8 index, s32 x, s32 y);
void army_org_draw_legion_formation_marker(s32 x, s32 y, u16 index, s32 slot);

#define MENU_HALF(offset) (*(u16 *)(g_army_org_workspace + (offset)))

typedef struct {
    u8 *archive;
    u8 *image;
} WindowImages;

void func_000A0DAC(s32 unused, s32 window_address, u8 layer)
{

    s16 alpha = *(s16 *)((u8 *)((ArmyOrgWindow *)window_address) + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + layer * sizeof(s16));
    s32 x;
    s32 y;
    s32 squad;
    s32 page;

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
        page = *(s32 *)(g_army_org_workspace + 0x1BD4);
        g_display_list_cursor = command + 1;
    }
    if (page == 18) {
        squad = ARMY_ORG_WORKSPACE->legions[MENU_HALF(0x18E)].squads[MENU_HALF(0x19E)];
    } else {
        squad = MENU_HALF(0x18C);
    }
    {
        CombatDrawCommand *commands = g_display_list_cursor;
        u8 *image;
        WindowImages *images = (WindowImages *)g_army_org_workspace;

        commands[0].first = 0xDE000000;
        commands[0].second = (u32)D_060047A0;
        commands[1].first = 0xFD500000;
        g_display_list_cursor = commands + 1;
        image = images->image;
        g_display_list_cursor = commands + 2;
        commands[1].second = (u32)(image + 0x948);
    }
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x73FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);
    if (squad >= 0x80) {
        army_org_draw_empty_panel_overlay(x, y + 4, *(s16 *)((u8 *)((ArmyOrgWindow *)window_address) + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + layer * sizeof(s16)), 0);
        army_org_draw_legion_formation_marker(x + 0x6E, y + 4, ARMY_ORG_WORKSPACE->legions[MENU_HALF(0x18E)].field_07, MENU_HALF(0x19E));
        return;
    }
    army_org_draw_panel_icon(x + 4, y + 4, 4);
    army_org_draw_panel_icon(x + 0x17, y + 4, 0);
    army_org_draw_signed_digits(x + 0x2C, y + 4, ARMY_ORG_WORKSPACE->squads[squad].number, 2);
    army_org_draw_movement_type_icon(ARMY_ORG_WORKSPACE->squads[squad].field_1D, x + 0x5A, y + 0x20);
    if (ARMY_ORG_WORKSPACE->squads[squad].legion != 0xFF) {
        u16 legion_slot = army_org_find_squad_slot_in_legion(squad);
        army_org_draw_legion_formation_marker(x + 0x6E, y + 4, ARMY_ORG_WORKSPACE->legions[ARMY_ORG_WORKSPACE->squads[squad].legion].field_07, legion_slot);
    }
    func_0004ef34(g_player_character_records[ARMY_ORG_WORKSPACE->squads[squad].members[
                      ARMY_ORG_WORKSPACE->squads[squad].leader]].record.name, x + 4, y + 0xC);
}
