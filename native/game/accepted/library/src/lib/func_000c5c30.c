#include "game/army_org.h"
#include "game/character_record.h"

u16 func_000be27c(u8 table_mode, u8 character);
u16 func_000be494(u8 table_mode, u8 character);
s32 func_000c0c68(ArmyOrgSquad *squad, u8 member, u8 row);

s32 func_000c5c30(u8 squad_index, u8 mode, u8 *member_count)
{
    s32 total = 0;
    s32 slot;
    ArmyOrgSquad *squad;

    *member_count = 0;
    squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = squad->members[slot];
        if (member >= PLAYER_CHARACTER_TABLE_COUNT && ((mode == 2) | (mode == 5))) {
            continue;
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            u32 character_address = (u32)g_player_character_records + member * sizeof(CharacterRecord56);
            switch (mode) {
            case 2:
                total += ((CharacterRecord56 *)character_address)->record.level;
                break;
            case 3:
                total += func_000c0c68(squad, member, 2 - slot / 3);
                break;
            case 4:
                total += func_000be27c(0, member);
                total += func_000be494(0, member);
                break;
            case 5:
                total += ((CharacterRecord56 *)character_address)->record.alignment;
                break;
            }
            (*member_count)++;
        }
    }
    return total;
}
