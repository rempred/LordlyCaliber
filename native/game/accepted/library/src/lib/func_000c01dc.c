#include "game/army_org.h"
#include "game/character_record.h"
#include "game/character_equipment.h"

extern u8 D_801EF3B8[], D_80191010[], D_80190F81, D_80193BD1[][56];
extern u8 D_80187C59[][72];
extern u8 class_get_leadership(int, int), func_000431a8(int, int);
extern s32 func_000bedb8(s32, s32);

static inline u8 available(CharacterRecord *c)
{
    u8 ok = 1;
    if (!c->primary_class_id || (c->status_flags & 4) || !c->hp) ok = 0;
    return ok;
}

static inline u8 special_class(u8 member)
{
    u8 result = 0;
    if (member >= 100 || member == 0) {
        /* Reserve entries have no character class here. */
    } else {
        u8 cls = D_80193BD1[member][0];
        if ((u8)(cls - 81) < 3) result = 1;
        else if (cls == 163) result = 1;
    }
    return result;
}

static inline u8 find_squad(u8 member)
{
    int i, slot;
    for (i = 0; i < 30; i++) {
        ArmyOrgSquad *row = &ARMY_ORG_WORKSPACE->squads[i];
        if (row->leader != 255) {
            for (slot = 0; slot < 9; slot++) {
                if (row->members[slot] == member) return i;
            }
        }
    }
    return 255;
}

static inline u8 find_legion(u8 squad)
{
    int i, slot;
    for (i = 0; i < 10; i++) {
        ArmyOrgLegion *row = &ARMY_ORG_WORKSPACE->legions[i];
        if (row->count) {
            for (slot = 0; slot < 5; slot++) {
                if (row->squads[slot] == squad) return i;
            }
        }
    }
    return 255;
}

static inline u8 commander_squad(u8 squad)
{
    u8 result = 0;
    if (squad < 128 && (ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
        u8 legion = find_legion(squad);
        if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == squad) result = 1;
    }
    return result;
}

static inline int is_high_class(CharacterRecord *c)
{
    return c->primary_class_id >= 81;
}

static inline u8 class_byte(u8 value)
{
    return value;
}

static inline u8 effective_secondary(u8 primary, u8 secondary)
{
    u8 override = D_801EF3B8[primary];
    if (override && D_80187C59[primary][0] == secondary) secondary = override;
    return secondary;
}

static inline u8 usable_equipment(CharacterRecord *c)
{
    s32 slot;
    s32 mask = 1;
    u8 count;

    for (slot = 0, count = 0; slot < 4; slot++, mask <<= 1) {
        if ((u16)g_army_org_default_equipment_getters[slot](c->primary_class_id, c->secondary_class_id) &&
            !(func_000431a8(c->primary_class_id, c->secondary_class_id) & mask)) {
            count++;
        }
    }
    return count;
}

s32 func_000c01dc(u8 member, u16 checks, u8 mode)
{
    u8 character = member < 100 ? member : 0;
    s32 result = -1;
    u8 *state = &ARMY_ORG_WORKSPACE->members[member].flags;
    CharacterRecord *c = &g_player_character_records[character].record;
    if (checks & 128) {
        if (member == 255) result = 8;
    }
    if (result >= 0) return result;
    {
        u8 loaded = c->primary_class_id;
        if ((u8)loaded == 0) result = 0;
        if (result >= 0) return result;
        if ((checks & 256) && mode == 9) {
            u8 primary = loaded;
            u32 secondary = c->secondary_class_id;
            u8 mapped, override;
            override = D_801EF3B8[(u8)primary];
            mapped = primary;
            if (!override) mapped = D_80187C59[mapped][0];
            else mapped = override;
            if (primary >= 81U && (!mapped || (mapped != 0 && mapped >= 42))) result = 9;
            else if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||
                    (secondary >= 42U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 10;
        }
        if (result >= 0) return result;
    }
    if (checks & 4) {
        u8 primary = c->primary_class_id;
        u32 secondary = c->secondary_class_id;
        u8 mapped, override;
        override = D_801EF3B8[(u8)primary];
        mapped = primary;
        if (!override) mapped = D_80187C59[mapped][0];
        else mapped = override;
        if (primary >= 81U && ((u32)(secondary - 36) < 3 || !mapped || (mapped != 0 && mapped >= 42)))
            result = 3;
    }
    if (result >= 0) return result;
    if ((checks & 1) && (*state & 16)) result = 1;
    if (result >= 0) return result;
    if (checks & 2) {
        if (member >= 100) {
            if (D_80191010[member] & 4) result = 2;
        } else if (!available(c)) result = 2;
    }
    if (result >= 0) return result;
    if ((checks & 8) && special_class(member)) result = 4;
    if (result >= 0) return result;
    if ((checks & 16) && (u8)army_org_is_squad_leader(member)) result = 5;
    if (result >= 0) return result;
    if (checks & 32) {
        if (!member) result = 6;
    }
    if (result >= 0) return result;
    if (checks & 64) {
        if (member != 255 && member >= 100) result = 7;
    }
    if (result >= 0) return result;
    if (checks & 256) {
        u32 secondary = c->secondary_class_id;
        u8 primary = c->primary_class_id;
        switch (mode) {
        case 1:
            if (!usable_equipment(c)) result = 9;
            break;
        case 2:
            if (is_high_class(c)) result = 9;
            break;
        case 3:
            if (!class_get_leadership(primary, secondary) || (*state & 10)) result = 9;
            else if (member < 100 && !available(c)) result = 10;
            break;
        case 4:
            if (*state & 10) result = 9;
            break;
        case 5: {
            u8 leadership = class_get_leadership(primary, secondary);
            if (!leadership) result = 9;
            else if ((*state & 48) == 48 && commander_squad(find_squad(member)) && leadership != 2)
                result = 10;
            else if (member < 100 && !available(c)) result = 11;
            break;
        }
        case 6: {
            u8 mapped = D_801EF3B8[(u8)primary];
            if (!mapped) mapped = D_80187C59[(u8)primary][0];
            if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||
                (secondary >= 42U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 9;
            break;
        }
        case 7:
            if (!(c->equipment_slot_0 | c->equipment_slot_1 | c->equipment_slot_2 | c->equipment_slot_3))
                result = 9;
            break;
        case 8:
            if (!member && !D_80190F81) result = 9;
            else if (*state & 10) result = 10;
            break;
        case 9: {
            u16 choice;
            /* KMC barrier: preserves register allocation and zero-extension elision for secondary. */
            do { secondary = effective_secondary(primary, secondary); } while (0);

            choice = *(u16 *)(g_army_org_workspace + 0x5E8);
            if (class_byte(secondary) == choice) result = 12;
            else if (!(u8)func_000bedb8(character, (u8)choice)) result = 11;
            break;
        }
        case 10: {
            u8 effective;
            u16 choice;
            choice = *(u16 *)(g_army_org_workspace + 0x5E8);
            /* Both paths retain the same class byte across the menu selection comparison. */
            if (secondary != choice) effective = class_byte(secondary);
            else effective = class_byte(secondary);
            if (effective != choice && !(u8)func_000bedb8(character, (u8)choice)) result = 9;
            break;
        }
        }
    }
    return result;
}
