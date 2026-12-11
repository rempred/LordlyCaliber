#include "game/army_org.h"
#include "game/character_record.h"

s32 event_flag_test(s16 flag);

u16 func_000c454c(void)
{
    s32 member;
    s32 restricted_class;
    s32 member_offset;
    u16 count;
    u32 record_address;

    member = 0;
    count = 0;
    restricted_class = 0x54;
    member_offset = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members);
    record_address = (u32)g_player_character_records;
    for (; member < ARMY_ORG_MEMBER_INIT_COUNT;
         member_offset += sizeof(ArmyOrgMember), member++, record_address += sizeof(CharacterRecord56)) {
        u8 *flags = g_army_org_workspace + member_offset;
        s32 class_id = *(u8 *)(record_address + ARMY_ORG_OFFSETOF(CharacterRecord, secondary_class_id));

        if ((member == 0) | (member >= PLAYER_CHARACTER_TABLE_COUNT)) {
            *flags |= 0x80;
        } else if ((u32)(class_id - 0x51) < 3) {
            *flags |= 0x80;
        } else if (class_id == restricted_class && !event_flag_test(1)) {
            *flags |= 0x80;
        } else if (class_id) {
            if (*flags & (ARMY_ORG_FLAG_LOCKED | ARMY_ORG_FLAG_SOLDIER)) {
                *flags |= 0x80;
            } else {
                *flags &= 0x7F;
                count++;
            }
        }
    }
    return count;
}


