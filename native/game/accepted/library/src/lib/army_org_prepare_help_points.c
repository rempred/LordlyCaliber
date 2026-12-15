/*
 * Load the requested army help points and disable those that do not apply
 * to the selected member, squad, legion or class. Select the first enabled point.
 */
#include "game/army_org.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

typedef struct {
    s16 *list;
    s16 x, y;
    s32 unknown08;
} MenuEntry;

extern const MenuEntry D_801EF728[];
extern EquipmentSelector g_army_org_default_equipment_getters[];
void army_org_play_sound_effect(s32 request);
void func_000c4e5c(u8 *menu, s16 *list, s16 x, s16 y);
u8 army_org_get_legion_menu_flag(void);
u8 class_get_leadership(s32 primary, s32 secondary);

void func_000c4a40(void *object, s32 request)
{
    u8 *menu;
    u16 selection;
    s32 index, count;
    u8 *state, *flags;
    ArmyOrgSquad *unit;
    s32 unit_index;
    CharacterRecord *character;
    s16 character_index;
    u8 class_id;

    menu = object;
    selection = request;
    army_org_play_sound_effect(0x2E1);
    *(s16 *)(g_army_org_workspace + 0x90) = selection;
    /* Keep the list load after the workspace store under KMC. */
    func_000c4e5c(menu, *(s16 **)&D_801EF728[selection].list,
                  D_801EF728[selection].x, D_801EF728[selection].y);
    switch (selection) {
    case 9:
        if (!army_org_get_legion_menu_flag()) {
            menu[0xB]++;
        }
        break;
    case 0: case 1: case 5: case 6:
        state = g_army_org_workspace;
        character_index = *(s16 *)(state + 0x18A);
        flags = &((ArmyOrgWorkspace *)state)->members[character_index].flags;
        character = &g_player_character_records[character_index].record;
        if (!(*flags & 0x20)) {
            menu[0xB]++;
        }
        if (!(*flags & 8)) {
            menu[0xC]++;
        }
        character_index = *(s16 *)(g_army_org_workspace + 0x18A);
        if (character_index == 0) {
            menu[8]++;
            for (index = 5; index < 10; index++) {
                (menu + index)[8]++;
            }
            menu[0xA]++;
            menu[0x12]++;
            menu[0x13]++;
            menu[0x14]++;
            menu[0x17]++;
        } else if (character_index >= 100) {
            menu[8]++;
            for (index = 5; index < 11; index++) {
                (menu + index)[8]++;
            }
            menu[9]++;
            menu[0x18]++;
        } else {
            if (!class_get_leadership(character->primary_class_id, character->secondary_class_id)) {
                menu[0x10]++;
            }
            menu[9]++;
            menu[0xA]++;
            menu[0x17]++;
            menu[0x18]++;
        }
        break;
    case 2: case 3:
        state = g_army_org_workspace;
        unit_index = *(u16 *)(state + 0x18C);
        unit = &((ArmyOrgWorkspace *)state)->squads[unit_index];
        if (!(unit->flags & 8) && unit->legion == 0xFF) {
            menu[9]++;
        }
        for (index = unit->item_count; index < 10; index++) {
            (menu + index)[0xD]++;
        }
        break;
    case 7:
        count = 0;
        for (index = 0; index < 4; index++) {
            class_id = g_army_org_workspace[0x5E9];
            count += (u16)g_army_org_default_equipment_getters[index](class_id, class_id) != 0;
        }
        for (; count < 4; count++) {
            (menu + count)[0xD]++;
        }
        break;
    case 8: {
        u8 *cursor;
        index = 0;
        cursor = menu;
        for (; index < 4; index++) {
            if (!g_army_org_workspace[0x60C] ||
                !(u16)g_army_org_default_equipment_getters[index](g_army_org_workspace[0x5E9], g_army_org_workspace[0x5E9])) {
                cursor[0xB]++;
                cursor++;
            } else {
                cursor++;
            }
        }
        break;
    }
    case 10:
        state = g_army_org_workspace;
        unit_index = *(u16 *)(state + 0x18C);
        unit = &((ArmyOrgWorkspace *)state)->squads[unit_index];
        if (unit->legion == 0xFF) {
            menu[0xB]++;
        }
        break;
    }
    for (index = 0; (menu + index)[8]; index++) {
    }
    *(s32 *)(menu + 0x3C) = index;
}
