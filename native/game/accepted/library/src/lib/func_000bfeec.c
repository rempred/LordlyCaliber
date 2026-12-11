#include "game/army_org.h"
#include "game/character_record.h"

extern u8 D_80193BD1[][56];
extern u8 class_get_leadership(s32, s32);

static inline ArmyOrgSquad *squad_row(u8 index)
{
    return &ARMY_ORG_WORKSPACE->squads[index];
}

static inline int special_class(u8 member)
{
    int result = 0;
    if (member >= 100 || member == 0) {
        /* Reserve entries have no character class here. */
    } else {
        u8 cls = D_80193BD1[member][0];
        if ((u8)(cls - 0x51) < 3)
            result = 1;
        else if (cls == 0xA3)
            result = 1;
    }
    if (result) return 1;
    return 0;
}

static inline u8 leader_available(ArmyOrgSquad *row)
{
    CharacterRecord *character = &g_player_character_records[row->members[row->leader]].record;
    u8 available = 1;
    if (!character->primary_class_id || (character->status_flags & 4) || !character->hp)
        available = 0;
    return available;
}

static inline int leader_class(u8 squad)
{
    ArmyOrgSquad *selected = squad_row(squad);
    CharacterRecord *leader = &g_player_character_records[selected->members[selected->leader]].record;
    return class_get_leadership(leader->primary_class_id, leader->secondary_class_id) == 2;
}

static inline int special_squad(u8 squad)
{
    u8 *base = g_army_org_workspace;
    u8 *row = base + squad * (s32)sizeof(ArmyOrgSquad);
    u8 member = ((ArmyOrgWorkspace *)(row + ((ArmyOrgWorkspace *)row)->squads[0].leader))->squads[0].members[0];
    if (special_class(member)) return 1;
    return 0;
}

s32 func_000bfeec(u8 squad, u16 checks, u8 mode)
{
    s32 result = -1;
    ArmyOrgSquad *row = squad_row(squad);

    if (checks & 8)
        result = squad >= 129 ? 4 : -1;
    if (result >= 0) return result;
    if (row->leader == 255) result = 0;
    if (result >= 0) return result;
    if ((checks & 1) && (row->flags & 0x10)) result = 1;
    if (result >= 0) return result;
    if (checks & 2) {
        if (special_squad(squad)) result = 2;
    }
    if (result >= 0) return result;
    if (checks & 4) {
        if (leader_class(squad))
            result = 3;
    }
    if (result >= 0) return result;
    if (checks & 16) {
        switch (mode) {
        case 1:
            if (row->flags & 2) result = 5;
            else if (!leader_available(row)) result = 6;
            break;
        case 2:
            if ((row->flags & 16) && !leader_available(row)) result = 5;
            break;
        }
    }
    return result;
}
