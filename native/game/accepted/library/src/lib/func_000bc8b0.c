#include "game/army_org.h"
#include "game/character_record.h"

u8 class_get_leadership(s32 primary_class, s32 secondary_class);

static inline s32 character_is_available(const CharacterRecord *character)
{
    s32 available = 1;

    if (!character->primary_class_id ||
        (character->status_flags & CHARACTER_STATUS_PETRIFIED) || !character->hp) {
        available = 0;
    }
    return available;
}

u16 func_000bc8b0(void)
{
    s32 index;
    s32 offset;
    u16 count;

    for (count = 0, index = 1, offset = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members) + sizeof(ArmyOrgMember);
         index < PLAYER_CHARACTER_TABLE_COUNT;
         offset += sizeof(ArmyOrgMember), index++) {
        CharacterRecord *character = &g_player_character_records[index].record;
        ArmyOrgMember *member = (ArmyOrgMember *)(g_army_org_workspace + offset);
        u8 primary = character->primary_class_id;
        u8 secondary = character->secondary_class_id;

        if (secondary && !(member->flags & 0xA) && class_get_leadership(primary, secondary)) {
            if ((u8)character_is_available(character)) {
                count++;
            }
        }
    }
    return count;
}

