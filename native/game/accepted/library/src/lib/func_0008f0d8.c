#include "game/army_org_menu_panel.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

extern u8 D_060047A0[], D_801EE868[];
extern void *D_801EE4E8;
extern u16 g_player_soldier_hp_table[], D_80190F82;
extern u8 class_get_leadership(s32 primary, s32 secondary);
extern u8 class_get_item_capacity(s32 primary, s32 secondary);
extern void func_0008b234(s32 x, s32 y, s32 alpha);
extern void func_0008d454(s32 x, s32 y, u8 alignment);
extern void func_0008d66c(u8 index, s32 x, s32 y);
extern void func_0008d8ec(s32 x, s32 y, u16 index, s32 slot);
extern u16 func_000b86f8(u8 member);
extern s32 func_000ba8a8(s32 member);
extern s32 army_org_find_squad_legion(s32 squad);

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

static inline void draw_alignment_mark(s32 x, s32 y, u8 alignment)
{
    u16 band = alignment / (100.0f / 7.0f);
    s32 icon;

    if (band > 6) {
        band = 6;
    }
    switch (band) {
        case 0:
        case 1:
            icon = 10;
            break;
        case 5:
        case 6:
            icon = 12;
            break;
        default:
            icon = 11;
            break;
    }
    func_00087200(x + (~(band * 2 - 12) + 1), y + 8, icon);
}

static inline void draw_leadership_icon(s32 x, s32 y, s32 primary, s32 secondary)
{
    s32 badge = class_get_leadership(primary, secondary);
    if (badge) {
        ArmyOrgPanelAssets *assets;
        u8 *palette;

        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        assets = ARMY_ORG_PANEL_ASSETS;
        palette = assets->palette + 0x40;
        if (badge == 2) {
            palette = assets->palette + 0x60;
        }
        func_00087b30(palette, assets->image + ((badge << 7) + 0x450), 16, 16, 2);
        func_00087200(x, y, 13);
    }
}

static inline void draw_hp(s32 x, s32 y, u16 hp, u16 maximum)
{
    func_00087200(x, y, 2);
    func_000885a8(x + 20, y, hp, -3);
    func_00087200(x + 42, y, 7);
    func_000885a8(x + 50, y, maximum, -3);
}

static inline void draw_member_footer(s32 x, s32 y)
{
    CombatDrawCommand *cmd = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;

    cmd[0].first = 0xE7000000;
    cmd[0].second = 0;
    g_display_list_cursor = cmd + 1;
    cmd[1].first = 0xD7000002;
    cmd[1].second = 0x80008000;
    g_display_list_cursor = cmd + 2;
    func_00087b30(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);
    func_00087200(x, y, 0x4D);
}

static inline void draw_element(s32 x, s32 y, s32 element)
{
    CombatDrawCommand *cmd = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;
    cmd->first = 0xDE000000;
    cmd->second = (u32)D_801EE868;
    g_display_list_cursor = cmd + 1;
    func_00087b30(assets->palette + ((element << 5) + 0x1E0),
                  assets->image + ((element << 7) + 0x1868), 16, 80, 2);
    func_00087200(x, y, 0x54);
}

void func_0008f0d8(s32 index, s32 x, s32 y, s32 alpha)
{
    s32 class_id;
    s32 alternate_id;
    s32 primary, secondary;
    s32 squad;
    s32 character_top;
    s32 soldier_top;
    s32 empty_top;
    s32 member;
    s32 marker_x;
    s32 marker_y;
    s32 slot;
    ArmyOrgMember *entry;
    ArmyOrgPanelAssets *marker_assets;
    ArmyOrgPanelAssets *assets;
    ArmyOrgLegion *legion;
    CharacterRecord56 *character;
    s16 squad_member;

    member = index & 0xFF;
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        alternate_id = 1;
        class_id = 1;
        character = g_player_character_records;
    } else {
        character = &g_player_character_records[member];
        class_id = character->record.primary_class_id;
        alternate_id = character->record.secondary_class_id;
    }
    if (member == ARMY_ORG_EMPTY_SLOT) {
        func_0008acf0(x + 104, y + 33, alpha, 0);
        draw_element(x + 14, y + 18, 0);
        empty_top = y + 4;
        load_panel_numbers();
        func_00087200(x + 2, empty_top, 0);
        func_00087200(x + 88, empty_top, 1);
        func_00087200(x + 124, empty_top, 3);
        func_00087200(x + 198, empty_top, 2);
        func_00087200(x + 240, empty_top, 7);
        func_0008d66c(0xFFU, x + 237, y + 20);
        draw_member_footer(x + 168, y + 3);
        return;
    }
    if (ARMY_ORG_WORKSPACE->members[member].flags & 0x10) {
        func_0008b234(x + 96, y, alpha);
    }
    if (alternate_id != 1) {
        func_0008d454(x + 32, y + 18, character->record.alignment);
        draw_leadership_icon(x + 2, y + 17, class_id, alternate_id);
    }
    draw_element(x + 14, y + 18, character->record.element);
    assets = ARMY_ORG_PANEL_ASSETS;
    squad_member = member;
    entry = &((ArmyOrgWorkspace *)assets)->members[squad_member];
    func_00087b30(assets->palette + 0x420, assets->image + 0x39C8, 0x40U, 0x10U, 2U);
    marker_x = x + 64;
    marker_y = y + 1;
    if (entry->flags & 8) {
        marker_assets = ARMY_ORG_PANEL_ASSETS;
        func_00087b30(marker_assets->palette + 0x420, marker_assets->image + 0x39C8, 0x40U, 0x10U, 2U);
        func_00087200(marker_x, marker_y, 0x17);
        if (entry->flags & 0x20) {
            squad = func_000ba8a8(squad_member) & 0xFF;
            legion = &ARMY_ORG_WORKSPACE->legions[(u8)army_org_find_squad_legion(squad)];
            for (slot = 0; slot < 5; slot++) {
                if (legion->squads[slot] == squad) {
                    break;
                }
            }
            func_0008d8ec(marker_x - 20, marker_y, legion->field_07, (u16)slot);
        }
    }
    load_panel_numbers();
    if (member < PLAYER_CHARACTER_TABLE_COUNT) {
        draw_alignment_mark(x + 32, y + 18, character->record.alignment);
        character_top = y + 4;
        func_00087200(x + 2, character_top, 0);
        func_00087200(x + 88, character_top, 1);
        func_00087200(x + 124, character_top, 3);
        draw_hp(x + 198, character_top, character->record.hp, character->record.max_hp);
        func_000885a8(x + 19, character_top, (s32)character->field_34, 2);
        func_000885a8(x + 103, character_top, (s32)character->record.level, 0);
        func_000885a8(x + 143, character_top, (s32)character->experience, 0);
        func_000885a8(x + 178, character_top, class_get_item_capacity(class_id, alternate_id), 1);
    } else {
        soldier_top = y + 4;
        func_000885a8(x + 8, soldier_top, func_000b86f8((u8)member), 1);
        func_00087200(x + 19, soldier_top, 7);
        func_000885a8(x + 31, soldier_top, 3, 1);
        func_000885a8(x + 178, soldier_top, 1, 1);
        draw_hp(x + 198, soldier_top, g_player_soldier_hp_table[member], D_80190F82);
    }

    primary = (u8)class_id;
    secondary = (u8)alternate_id;
    func_0008d66c(class_get_movement_type(primary, secondary), x + 237, y + 20);
    draw_member_footer(x + 168, y + 3);
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        func_0004ef34(D_801EE4E8, x + 54, y + 19);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 19);
    } else {
        func_0004ef34(character->record.name, x + 54, y + 19);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 19);
    }
}
