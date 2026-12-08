#include "game/army_org.h"
#include "game/character_record.h"

#define EXCLUDED_RELATED_CLASS(id) \
    (((id) & 0xFF) == 0 || ((((id) & 0xFF) != 0) & (((id) & 0xFF) >= 0x2A)))

static inline int find_unit(u8 character)
{
    int unit, member;
    for (unit = 0; unit < 30; unit++) {
        ArmyOrgSquad *record = &ARMY_ORG_WORKSPACE->squads[unit];
        if (record->leader != 0xFF) {
            for (member = 0; member < 9; member++) {
                if (record->members[member] == character) {
                    return unit;
                }
            }
        }
    }
    return 0xFF;
}

static inline int related_class(u32 primary)
{
    u32 override = ((u8 *)0x801EF3B8)[primary];
    if (override == 0) {
        return ((u8 *)0x80187C59)[primary * 72];
    }
    return override;
}

s32 func_000bc984(void)
{
    int character, count;
    for (character = 0, count = 0; character < 220; character++) {
        CharacterRecord *record = &g_player_character_records[character].record;
        u8 *flags = &ARMY_ORG_WORKSPACE->members[character].flags;
        u32 primary = record->primary_class_id;
        u32 secondary = record->secondary_class_id;
        u32 related = related_class(primary);
        if ((character == 0) | (character >= 100)) {
            *flags |= 0x80;
        } else if ((u8)secondary != 0) {
            if (*flags & 0x10) {
                *flags |= 0x80;
            } else {
                if (*flags & 8) {
                    ArmyOrgSquad *unit = &ARMY_ORG_WORKSPACE->squads[(u8)find_unit(character)];
                    if (unit->members[unit->leader] == character) {
                        *flags |= 0x80;
                        continue;
                    }
                    if (secondary - 0x24U < 3 ||
                        (secondary >= 0x2A && EXCLUDED_RELATED_CLASS(related))) {
                        *flags |= 0x80;
                        continue;
                    }
                } else if (secondary - 0x24U < 3 ||
                           ((u8)secondary >= 0x2A && EXCLUDED_RELATED_CLASS(related))) {
                    *flags |= 0x80;
                    continue;
                }
                /* The single-pass block preserves KMC loop weighting for the counter. */
                do {
                    *flags &= 0x7F;
                    count++;
                } while (0);
            }
        }
    }
    return (u16)count;
}
