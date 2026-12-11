#include "game/army_org_selection_list.h"
#include "game/army_org_selection_message.h"
#include "game/character_equipment_preview.h"
#include "game/equipment_data.h"

extern s32 D_801939DC[];
u8 class_get_leadership(s32 primary, s32 secondary);
void func_000bd3d0(s32 table, s32 character, u8 *primary, u8 *secondary);

s32 func_000c58b0(u8 selection)
{
    u8 primary, secondary, member;
    u8 class_id;
    u16 equipment;
    u16 squad_index;
    s32 index;
    s32 count;
    u8 member_class;
    s32 result;

    switch (selection) {
    case 1:
        member = g_army_org_workspace[ARMY_ORG_OFFSETOF(ArmyOrgSelection, member) + 1];
        if ((member >= PLAYER_CHARACTER_TABLE_COUNT) | (member == 0)) {
            member_class = 1;
        } else {
            s16 secondary_id = (s8)g_player_character_records[member].record.secondary_class_id;
            member_class = secondary_id;
        }
        result = 0x160000 | member_class;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        member = g_army_org_workspace[ARMY_ORG_OFFSETOF(ArmyOrgSelection, member) + 1];
        result = 0x100000 | army_org_get_character_equipment(
            0, member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0, (u8)(selection + 0xFF));
        break;
    case 6:
        squad_index = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
        D_801939DC[0] = ARMY_ORG_WORKSPACE->squads[squad_index].field_1E;
        result = 0x15002E;
        break;
    case 8:
        func_000bd3d0(0, g_army_org_workspace[ARMY_ORG_OFFSETOF(ArmyOrgSelection, member) + 1],
                      &primary, &secondary);
        result = class_get_leadership(primary, secondary) == 2 ? 0x150005 : 0x150004;
        break;
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
        squad_index = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
        equipment = ARMY_ORG_WORKSPACE->squads[squad_index].items[selection - 9];
        if (equipment) {
            D_801939DC[0] = equipment;
            D_801939DC[1] = ITEM_TABLE[equipment].price;
            result = 0x15002F;
        } else {
            result = 0x150026;
        }
        break;
    case 19:
        class_id = g_army_org_workspace[0x5E9];
        result = class_id ? (0x160000 | class_id) : 0x150048;
        break;
    case 20:
    case 21:
    case 22:
    case 23:
        class_id = g_army_org_workspace[0x5E9];
        count = 0;
        for (index = 0; index < 4; index++) {
            equipment = g_army_org_default_equipment_getters[index](class_id, class_id);
            if (equipment) {
                if (count == selection - 20) {
                    break;
                }
                count++;
            }
        }
        result = 0x100000 | equipment;
        break;
    case 24:
    case 25:
    case 26:
    case 27:
        class_id = g_army_org_workspace[0x5E9];
        equipment = g_army_org_default_equipment_getters[selection - 24](class_id, class_id);
        D_801939DC[0] = equipment;
        D_801939DC[1] = equipment_get_price(equipment);
        D_801939DC[2] = g_equipment_table[equipment].flags & 0x80 ? 0x6D : 0x6C;
        result = 0x150042;
        break;
    case 28:
        member = g_army_org_workspace[ARMY_ORG_OFFSETOF(ArmyOrgSelection, member) + 1];
        if ((member >= PLAYER_CHARACTER_TABLE_COUNT) | (member == 0)) {
            primary = secondary = 1;
        } else {
            primary = g_player_character_records[member].record.primary_class_id;
            secondary = g_player_character_records[member].record.secondary_class_id;
        }
        result = (class_get_movement_type(primary, secondary) + 0x6D) | 0x150000;
        break;
    case 0:
    default:
        result = 0x30000;
        break;
    }
    return result;
}

