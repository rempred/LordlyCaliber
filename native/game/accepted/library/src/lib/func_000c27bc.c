#include "game/army_org_selection_list.h"
#include "game/battle_clash.h"
#include "game/character_record.h"

extern u8 D_801EF474[];
extern s8 D_801EF480[];
u8 class_get_unit_size(s32 primary, s32 secondary);
u8 class_get_leadership(s32 primary, s32 secondary);
u8 func_000bf728(u8 squad, u8 member, u8 slot);
u8 func_000c2650(u8 member);
s32 func_000bea34(u8 member);
s32 func_000bba9c(void *record);
s32 func_000ba8a8(s32 member);
s32 army_org_find_squad_legion(s32 squad);
s32 func_000beb18(u8 member);
u8 func_000bbb9c(u8 legion);

#define SELECTION ((ArmyOrgSelection *)g_army_org_workspace)
#define LIST_MODE (*(u16 *)(g_army_org_workspace + 0x182))
#define SECOND_SLOT (*(u16 *)(g_army_org_workspace + 0x19C))
#define SELECTED_SQUAD (ARMY_ORG_WORKSPACE->squads[SELECTION->squad])

static inline u8 has_formation_neighbor(u8 member)
{
    u8 *menu = g_army_org_workspace;
    s32 found = 0;
    s32 slot = (u8)((ArmyOrgSelection *)menu)->formation_slot;
    u16 squad_index = ((ArmyOrgSelection *)menu)->squad;

    if ((u8)slot < 9) {
        s32 direction;
        ArmyOrgSquad *squad = &((ArmyOrgWorkspace *)menu)->squads[squad_index];
        u8 mask = D_801EF474[slot];

        for (direction = 0; direction < 8; direction++) {
            if ((mask >> direction) & 1) {
                u8 neighbor = squad->members[slot + D_801EF480[direction]];

                if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != member)) {
                    found++;
                    break;
                }
            }
        }
    }
    return found;
}

static inline s32 has_second_slot_neighbor(s32 member)
{
    u8 *menu = g_army_org_workspace;
    s32 found = 0;
    s32 direction;
    ArmyOrgSquad *squad;
    s32 slot;
    u8 mask;
    u8 neighbor;

    squad = &((ArmyOrgWorkspace *)menu)->squads[((ArmyOrgSelection *)menu)->squad];
    slot = *(u16 *)(menu + 0x19C);
    mask = D_801EF474[slot];
    for (direction = 0; direction < 8; direction++) {
        if ((mask >> direction) & 1) {
            neighbor = squad->members[slot + D_801EF480[direction]];
            if ((neighbor != ARMY_ORG_EMPTY_SLOT) & (neighbor != (u8)member)) {
                found++;
                break;
            }
        }
    }
    return found;
}

u8 func_000c27bc(u8 *message)
{
    u8 member;
    s32 other_member;
    s32 mode;
    u8 primary, secondary;
    u8 size;
    u8 result = 0;

    *message = 0;
    g_army_org_workspace[0xA2] = 0;
    member = SELECTED_SQUAD.members[SELECTION->formation_slot];
    mode = LIST_MODE;
    other_member = SELECTED_SQUAD.members[SECOND_SLOT];

    if ((u32)(mode - 1) < 2) {
        s16 selected = (s16)SELECTION->member;
        CharacterRecord *record = &g_player_character_records[0].record;
        if (selected < PLAYER_CHARACTER_TABLE_COUNT) {
            record = &g_player_character_records[selected].record;
        }
        primary = record->primary_class_id;
        secondary = record->secondary_class_id;
        size = class_get_unit_size(primary, secondary);
        result = 1;
        if (func_000bf728((u8)SELECTION->squad, (u8)SELECTION->member, (u8)SELECTION->formation_slot)
            && LIST_MODE == 2) {
            *message = 0x52;
            result = 0;
            goto done;
        }
        if ((s16)SELECTION->member == 0 && !g_player_soldier_pool.reserve_count && LIST_MODE == 2) {
            *message = 0x73;
            result = 0;
            goto done;
        }
        if (size == 2 && has_formation_neighbor((u8)SELECTION->member)) {
            *message = 0x22;
            result = 0;
            goto done;
        }
        if (func_000c2650((u8)SELECTION->member)) {
            *message = 0x21;
            result = 0;
            goto done;
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            if (LIST_MODE == 1 && ((g_army_org_workspace[0x9A] == 1) & (member < PLAYER_CHARACTER_TABLE_COUNT))) {
                if (class_get_unit_size(g_player_character_records[(u8)member].record.primary_class_id,
                                        g_player_character_records[(u8)member].record.secondary_class_id) == 2
                    && (u8)has_second_slot_neighbor(other_member)) {
                    *message = 0x22;
                    result = 0;
                    goto done;
                }
            }
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            if (LIST_MODE == 2 && (u8)func_000bea34(member)) {
                *message = 0x25;
                result = 0;
                goto done;
            }
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            if (LIST_MODE == 2 && SELECTED_SQUAD.leader == SELECTION->formation_slot
                && !class_get_leadership(primary, secondary)) {
                *message = 0x24;
                result = 0;
                goto done;
            }
        }
        if (member < PLAYER_CHARACTER_TABLE_COUNT && LIST_MODE == 2
            && SELECTED_SQUAD.leader == SELECTION->formation_slot && !(u8)func_000bba9c(record)) {
            *message = 0x78;
            result = 0;
            goto done;
        }
        if (member != ARMY_ORG_EMPTY_SLOT && LIST_MODE == 2) {
            u8 leads_legion = 0;
            u8 old_squad = func_000ba8a8(member);
            if (old_squad != ARMY_ORG_EMPTY_SLOT && (u8)army_org_find_squad_legion(old_squad) != ARMY_ORG_EMPTY_SLOT) {
                ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[old_squad];
                if (squad->members[squad->leader] == member) {
                    u8 legion = army_org_find_squad_legion(old_squad);
                    if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == old_squad) {
                        leads_legion++;
                    }
                }
            }
            if (leads_legion && class_get_leadership(primary, secondary) != 2) {
                *message = 0x81;
                result++;
                goto done;
            }
        }
        if (LIST_MODE != 1) {
            u8 cost = army_org_get_squad_slot_cost(SELECTION->squad) + (size == 2 ? 2 : 1);
            if (member != ARMY_ORG_EMPTY_SLOT) {
                cost -= class_get_unit_size(g_player_character_records[(u8)member].record.primary_class_id,
                                        g_player_character_records[(u8)member].record.secondary_class_id) == 2 ? 2 : 1;
            }
            if (cost >= 6) {
                *message = size == 2 ? 0x55 : 0x23;
                result = 0;
            }
            if (((*message == 0) & (member != ARMY_ORG_EMPTY_SLOT)) && (s16)SELECTION->member != 0
                && (u8)func_000beb18(member)) {
                u8 old_squad = func_000ba8a8(member);
                u8 legion_index = army_org_find_squad_legion(old_squad);
                ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[legion_index];
                if (legion->capacity == legion->count) {
                    *message = 0x80;
                    result++;
                    goto done;
                }
            }
        }
    } else if ((u16)mode == 0) {
        if (member == ARMY_ORG_EMPTY_SLOT) {
            *message = 0;
        } else if ((u8)func_000bea34(member)) {
            *message = 0x25;
        } else {
            if (member >= PLAYER_CHARACTER_TABLE_COUNT && (u8)func_000beb18(member)) {
                u8 old_squad = func_000ba8a8(member);
                u8 legion = army_org_find_squad_legion(old_squad);
                s32 slots = func_000bbb9c(legion) - 1;
                if (slots == army_org_count_squad_soldier_slots(SELECTION->squad)) {
                    *message = 0x80;
                }
                result = 1;
            } else {
                result++;
            }
        }
    } else if ((u16)mode == 6) {
        if (!(ARMY_ORG_WORKSPACE->members[member].flags & 0x80)) {
            result++;
        }
    } else if ((u16)mode == 1) {
        if (member != ARMY_ORG_EMPTY_SLOT) {
            result++;
        }
    } else {
        result = 1;
    }
done:
    return (u8)result;
}
