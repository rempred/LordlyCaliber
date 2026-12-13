/*
 * Army organization builds candidate counts and marks unavailable choices
 * with flag 0x80. The shared workspace holds ArmyOrgLegion at 0x10D4,
 * ArmyOrgSquad at 0x117C and ArmyOrgMember at 0x1872. A member flag is
 * the first byte of its row. Squad and legion flags follow the number.
 *
 * Check both the count and the flag writes when changing a filter. Some
 * scans only mark failures and leave earlier marks on successful rows.
 * Member assignment and legion membership use separate bits, 0x08 and
 * 0x20, which survive changes to availability.
 */
#include "game/army_org.h"
#include "game/character_record.h"
#include "game/scenario_item_effect.h"

extern CharacterRecord56 D_80193BC0_copy[];
extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];

unsigned char D_8016DEC4(int, int);
s32 army_org_is_character_available(void *entry);
u8 class_get_leadership(s32 primary_class, s32 secondary_class);
u8 army_org_squad_has_protected_leader(u8 squad);
s32 event_flag_test(s16 flag);

/* === Leadership and legion candidates === */
/*
 * Count potential leaders among the nine cells of squad_index. Mark
 * soldier IDs and zero D_8016DEC4 results unavailable. Clear bit 0x80
 * on each counted character. This scan has no separate HP or lock test.
 */
u16 army_org_count_squad_leader_candidates(u16 squad_index)
{
    s32 slot;
    s32 count;
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    for (slot = 0, count = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = squad->members[slot];
        if (member != ARMY_ORG_EMPTY_SLOT) {
            CharacterRecord *character = &D_80193BC0_copy[member].record;
            u8 *flags = &ARMY_ORG_WORKSPACE->members[member].flags;
            u8 primary_class = character->primary_class_id;
            u8 secondary_class = character->secondary_class_id;
            /* For a character, any nonzero result passes this leadership test. */
            if (member >= PLAYER_CHARACTER_TABLE_COUNT || D_8016DEC4(primary_class, secondary_class) == 0) {
                *flags |= 0x80;
            } else {
                count++;
                *flags &= 0x7F;
            }
        }
    }
    return count;
}

/*
 * Count unlocked squads whose leader has leadership 2 and passes the
 * availability check. Mark rejected squads that have a leader. Leave
 * successful rows unchanged regardless of existing legion assignment.
 */
u16 army_org_count_legion_commander_candidates(void)
{
    s32 index;
    u16 count;

    for (index = 0, count = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        u8 leader_slot = squad->leader;

        if (leader_slot != ARMY_ORG_EMPTY_SLOT) {
            u8 member = squad->members[leader_slot];
            if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                squad->flags |= 0x80;
            } else {
                /* Availability requires a primary class, nonzero HP and no petrification. */
                if (class_get_leadership(g_player_character_records[member].record.primary_class_id,
                                         g_player_character_records[member].record.secondary_class_id) != 2) {
                    squad->flags |= 0x80;
                } else if (!(u8)army_org_is_character_available(&g_player_character_records[member].record)) {
                    squad->flags |= 0x80;
                } else {
                    count++;
                }
            }
        }
    }
    return count;
}

/*
 * Count squads for legion selection. Mark protected leaders, locked led
 * squads and failures of the leader availability test. No leadership
 * value of 2 is required for these slots.
 */
u16 army_org_count_legion_squad_candidates(void)
{
    s32 index;
    s32 count;

    for (index = 0, count = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        /* The protection check comes before the explicit empty leader test. */
        if (army_org_squad_has_protected_leader(index)) {
            squad->flags |= 0x80;
        } else if (squad->leader != ARMY_ORG_EMPTY_SLOT) {
            /* Unlocked rows with bit 0x02 skip the health check and the count. */
            if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                squad->flags |= 0x80;
            } else if (!(squad->flags & 2)) {
                CharacterRecord *leader = &g_player_character_records[squad->members[squad->leader]].record;
                if (!(u8)army_org_is_character_available(leader)) {
                    squad->flags |= 0x80;
                } else {
                    count++;
                }
            }
        }
    }
    return count;
}

/*
 * Disable member zero. Return the number of remaining character rows
 * that pass the class and flag filters and yield nonzero D_8016DEC4.
 * Recompute bit 0x80 only on tested rows. HP is not checked here.
 */
u16 army_org_count_unassigned_leader_candidates(void)
{
    s32 member;
    u16 count;
    for (member = 0, count = 0; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        CharacterRecord *character = &D_80193BC0_copy[member].record;
        u8 primary_class = character->primary_class_id;
        u8 secondary_class = character->secondary_class_id;
        u8 *flags = &ARMY_ORG_WORKSPACE->members[member].flags;
        if (member == 0) {
            *flags |= 0x80;
        } else {
            /* Skip a missing secondary class or either bit in 0x0A, including assignment. */
            if (secondary_class == 0 || (*flags & 0xA)) {
                continue;
            }
            if (D_8016DEC4(primary_class, secondary_class) == 0) {
                *flags |= 0x80;
            } else {
                count++;
                *flags &= 0x7F;
            }
        }
    }
    return count;
}

/* === Lock filters === */
/*
 * Among 30 player squads, count unlocked rows with a leader. Mark
 * the locked rows that have a leader and leave the rest unchanged.
 */
u16 army_org_count_unlocked_squads(void)
{
    s32 index;
    s32 count;
    for (index = 0, count = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        if (squad->leader != ARMY_ORG_EMPTY_SLOT) {
            if (squad->flags & ARMY_ORG_FLAG_LOCKED) {
                squad->flags |= 0x80;
            } else {
                count++;
            }
        }
    }
    return count;
}

/*
 * Count unlocked nonempty legions in the first six rows. Mark locked
 * nonempty rows with 0x80. The workspace itself has twelve rows.
 */
u16 army_org_count_unlocked_legions(void)
{
    s32 index;
    s32 count;
    for (index = 0, count = 0; index < 6; index++) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[index];
        if (legion->count != 0) {
            if (legion->flags & 0x10) {
                legion->flags |= 0x80;
            } else {
                count++;
            }
        }
    }
    return count;
}

/* === Membership propagation === */
/* OR flags into each squad occupant except ID zero and the empty value 0xFF. */
static inline void set_member_flags(u8 squad, u8 flags)
{
    s32 slot;
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = ARMY_ORG_WORKSPACE->squads[squad].members[slot];
        if ((member != 0) & (member != ARMY_ORG_EMPTY_SLOT)) {
            /* Step by the two byte member stride to reach flags without touching kind. */
            s32 offset = member * (s32)sizeof(ArmyOrgMember) + (s32)ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members);
            *(g_army_org_workspace + offset) |= flags;
        }
    }
}

/* Set legion membership on the squad occupants without changing their assignment bit. */
void army_org_mark_squad_members_in_legion(u8 squad)
{
    set_member_flags(squad, 0x20);
}

/*
 * Set squad assignment and add 0x20 for a linked squad. An unlinked
 * squad leaves any previous legion bits intact.
 */
void army_org_mark_squad_members_assigned(u8 squad)
{
    set_member_flags(squad, ARMY_ORG_FLAG_ASSIGNED);
    if (ARMY_ORG_WORKSPACE->squads[squad].legion != ARMY_ORG_EMPTY_SLOT) {
        set_member_flags(squad, 0x20);
    }
}

/* === Release eligibility === */
/*
 * Return the number of releasable characters and update their selection
 * marks. This pass uses the secondary class. It excludes ID zero, soldier
 * IDs, locked rows and soldier flags, but allows assigned characters.
 */
u16 army_org_count_release_candidates(void)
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
    /* Walk the two byte flag rows and the 0x38 byte character rows in parallel. */
    for (; member < ARMY_ORG_MEMBER_INIT_COUNT;
         member_offset += sizeof(ArmyOrgMember), member++, record_address += sizeof(CharacterRecord56)) {
        u8 *flags = g_army_org_workspace + member_offset;
        /*
         * For IDs 1 to 99, classes 0x51 to 0x53 always fail and 0x54
         * requires event flag 1. Class zero leaves the previous mark alone.
         */
        s32 class_id = ((CharacterRecord56 *)record_address)->record.secondary_class_id;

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

/* === Consumable target filters === */
/*
 * For target mode 1, return the count of valid members and update their
 * 0x80 bits. Exclude ID zero and locked rows. A missing secondary class
 * can leave a character mark unchanged. Other modes update squad flags
 * and return zero even when an unlocked squad exists. No item is spent.
 * When changing a cap, also check the effect in func_00041098.
 */
/* Update target availability for the requested Army consumable. */
u16 func_000c4650(u16 item_id)
{
    u16 available = 0;
    s32 index;
    u8 capped;
    if (item_get_target_mode(item_id) == 1) {
        for (index = 0; index < ARMY_ORG_MEMBER_INIT_COUNT; index++) {
            CharacterRecord *character = &g_player_character_records[index].record;
            u8 *flags = &ARMY_ORG_WORKSPACE->members[index].flags;
            switch (item_id) {
            /* Items 1 and 2 test current HP against the relevant recovery limits. */
            case 1:
            case 2:
                if (index == 0 || (*flags & ARMY_ORG_FLAG_LOCKED)) {
                    goto disabled;
                }
                if (index >= PLAYER_CHARACTER_TABLE_COUNT) {
                    /*
                     * The biased HP table uses index 99 for the shared maximum
                     * and the member ID directly for each soldier group.
                     */
                    u16 hp = g_player_soldier_hp_table[index];
                    u16 maximum = g_player_soldier_hp_table[99];
                    u16 third;
                    if (hp == maximum) *flags |= 0x80;
                    else {
                        /*
                         * Test q and 2*q with q truncated before multiplication.
                         * Zero HP outside these equalities leaves flags alone.
                         */
                        third = maximum / 3U;
                        if (hp == third || hp == third * 2) *flags |= 0x80;
                        else if (hp != 0) {
                            *flags &= 0x7F;
                            available++;
                        }
                    }
                } else if (character->secondary_class_id != 0) {
                    /* Only a living character with HP unequal to max HP counts. */
                    if (character->hp == 0 || character->hp == character->max_hp) {
                        *flags |= 0x80;
                    } else {
                        *flags &= 0x7F;
                        available++;
                    }
                }
                continue;
            /* Item 6 needs nonzero HP and petrification bit 0x04 in either status table. */
            case 6:
                if (index == 0 || (*flags & ARMY_ORG_FLAG_LOCKED)) {
                    goto disabled;
                }
                if (index >= PLAYER_CHARACTER_TABLE_COUNT) {
                    if (g_player_soldier_hp_table[index] == 0 || !(D_80191010[index] & 4)) {
                        goto disabled;
                    }
                    *flags &= 0x7F;
                    available++;
                } else if (character->secondary_class_id != 0) {
                    if (character->hp == 0 || !(character->status_flags & CHARACTER_STATUS_PETRIFIED)) {
                        goto disabled;
                    }
                    *flags &= 0x7F;
                    available++;
                }
                continue;
            /* Item 7 accepts only characters at zero HP, excluding all soldier IDs. */
            case 7:
                if (index == 0 || (*flags & ARMY_ORG_FLAG_LOCKED) || index >= PLAYER_CHARACTER_TABLE_COUNT) {
                    goto disabled;
                }
                if (character->secondary_class_id != 0) {
                    if (character->hp != 0) {
                        *flags |= 0x80;
                    } else {
                        *flags &= 0x7F;
                        available++;
                    }
                }
                continue;
            /* Other single target items proceed to the character cap checks. */
            default:
                if (index == 0 || (*flags & ARMY_ORG_FLAG_LOCKED) || index >= PLAYER_CHARACTER_TABLE_COUNT) {
                    goto disabled;
                }
                if (character->secondary_class_id == 0) continue;
                break;
            }
            /* Separate cap checks preserve the branch delay slot after the class test. */
            capped = 0;
            /*
             * Item 9 stops at level 99. Items 10 to 16 stop at 999 for
             * max HP or the corresponding stat. Test the stored value before use.
             */
            switch (item_id) {
            case 9:
                if (character->level >= 99) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 10:
                if (character->max_hp >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 11:
                if (character->strength >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 12:
                if (character->vitality >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 13:
                if (character->intelligence >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 14:
                if (character->mentality >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 15:
                if (character->agility >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 16:
                if (character->dexterity >= 999) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            /* The two alignment items stop at opposite ends of the 0 to 100 range. */
            case 17:
                if (character->alignment >= 100) capped++;
                if (capped) {
                    goto disabled;
                }
                break;
            case 18:
                if (character->alignment == 0) capped++;
                /* Fall through to the shared final cap check. */
            default:
                /* Other IDs, including 19, have no extra cap test here. */
                if (capped) {
                    goto disabled;
                }
                break;
            }
            *flags &= 0x7F;
            available++;
            continue;
disabled:
            *flags |= 0x80;
        }
    } else {
        /* For squad targets, only the lock on each led squad controls availability. */
        for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
            ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
            if (squad->leader != ARMY_ORG_EMPTY_SLOT) {
                if (squad->flags & ARMY_ORG_FLAG_LOCKED) squad->flags |= 0x80;
                else squad->flags &= 0x7F;
            }
        }
    }
    return available;
}
