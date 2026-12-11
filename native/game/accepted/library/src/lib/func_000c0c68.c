#include "game/army_org_selection_list.h"
#include "game/army_org_formation_rows.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

u8 attack_resolve_effective_category(u8 *attack, s32 primary, s32 secondary,
        s32 attack_id, u8 element, u16 first, u16 second, u16 third, u16 fourth);
u16 func_000bdb74(u8 table, u8 member, u8 row);
u16 func_000bddcc(u8 table, u8 member, u8 row);
u16 func_000be024(u8 table, u8 member, u8 row);

s32 func_000c0c68(ArmyOrgSquad *squad, u8 member, u8 row)
{
    CharacterRecord *character;
    u8 primary, secondary, attack, category;
    s32 power;
    u8 selected_member = member;
    s32 count;

    if (selected_member >= PLAYER_CHARACTER_TABLE_COUNT) {
        character = &g_player_character_records[0].record;
        primary = secondary = 1;
    } else {
        character = &g_player_character_records[(u8)selected_member].record;
        primary = character->primary_class_id;
        secondary = character->secondary_class_id;
    }
    attack = data_000dbdd8.attack_for_row[row](primary, secondary);
    category = attack_resolve_effective_category(&attack, primary, secondary, attack,
                character->element, character->equipment_slot_0, character->equipment_slot_1,
                character->equipment_slot_2, character->equipment_slot_3);
    if ((u32)(g_attack_table[attack].field_06[1] - 1) < 2) {
        switch (category) {
        case 3:
            power = func_000be024(0, member, row);
            break;
        case 4:
        case 5:
            power = func_000bdb74(0, member, row);
            break;
        default:
            power = func_000bddcc(0, member, row);
            break;
        }
    } else {
        power = 0;
    }

    count = (u8)class_get_row_attack_count(primary, secondary, row);
    {
        u8 *menu = g_army_org_workspace;
        u16 leader;
        u8 slot;
        u16 flags = *(u16 *)(menu + 0xA4);
        CharacterRecord *leader_record;

        if (flags & 0x100) {
            slot = ((ArmyOrgSelection *)menu)->formation_slot;
            if (squad->members[slot] == ARMY_ORG_EMPTY_SLOT) {
                slot = squad->leader;
            }
            leader = squad->members[(u8)slot];
        } else if (flags & 0x400) {
            slot = menu[0x19B];
            leader = menu[0x18B];
            if (squad->members[slot] == ARMY_ORG_EMPTY_SLOT) {
                leader = squad->members[squad->leader];
            }
        } else {
            leader = squad->members[squad->leader];
        }
        leader_record = &g_player_character_records[(u8)leader].record;
        if (selected_member != (u8)leader && leader_record->secondary_class_id == 0x21 &&
                leader_record->hp) {
            if (!(leader_record->status_flags & CHARACTER_STATUS_PETRIFIED)) {
                count++;
            }
        }
    }
    return power * count;
}
