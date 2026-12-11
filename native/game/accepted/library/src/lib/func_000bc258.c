#include "game/army_org.h"
#include "game/member_sprite_count.h"

extern u8 D_80191010[];

u16 func_000bc258(void)
{
    s32 missing;
    s32 squad_index;
    s32 count;

    missing = 0;
    squad_index = 0;
    count = 0;
    ARMY_ORG_WORKSPACE->list_count_1DEC = 0;
    for (; squad_index < ARMY_ORG_PLAYER_SQUAD_LIMIT; squad_index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
        if (squad->leader != ARMY_ORG_EMPTY_SLOT && !(squad->flags & ARMY_ORG_FLAG_LOCKED)) {
            s32 slot;
            for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
                u8 member = squad->members[slot];
                if ((member != ARMY_ORG_EMPTY_SLOT) & (member >= ARMY_ORG_SOLDIER_MEMBER_START)) {
                    s32 soldier_count = func_00040FF4(0, member);
                    u16 soldiers = soldier_count;
                    if ((u8)soldiers && !(D_80191010[member] & 4) && (u8)soldiers != 3) {
                        ((u16 *)ARMY_ORG_WORKSPACE->list_entries)[count++] = member;
                        missing += 3 - (u8)soldier_count;
                    }
                }
            }
        }
    }
    ARMY_ORG_WORKSPACE->list_count_1DEC = count;
    return missing;
}
