#include "game/unit_cleanup.h"

#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#define FIELD(p, type, offset) (*(type *)((u32)(p) + (offset)))
extern u16 g_stage_clock_hour;
extern u8 g_player_character_records[], g_scenario_character_records[];
extern u8 D_801971F2[];
extern u8 D_80193BD8[], D_80195578[];
extern int stage_squad_get_movement_type(u8 *);
extern u8 stage_legion_get_movement_type(u8 *);
extern void func_801F6C48(MapUnit *);

static __inline__ s32 value_present(MapUnit *unit)
{
    u32 source_index = unit->squad_index;
    s32 value = D_801971F2[source_index * 25];
    s32 result = 0;
    if ((value == 0) | (value >= 100))
        return 0;
    if (source_index < 30)
        result = FIELD(D_80193BD8 + value * 56, u16, 0) != 0;
    else
        result = FIELD(D_80195578 + value * 52, u16, 0) != 0;
    return result;
}

static __inline__ s32 flag_present(MapUnit *unit)
{
    u32 source_index = unit->squad_index;
    /* Keep this query independent through the existing base-plus-two view. */
    s32 value = g_squad_records[source_index].members[0];
    s32 result = 0;
    if ((value == 0) | (value >= 100))
        return 0;
    {
        s32 flags;
        if (source_index < 30)
            flags = FIELD(D_80193BD8 + value * 56, u8, 0x1B) & 4;
        else
            flags = FIELD(D_80195578 + value * 52, u8, 0x1B) & 4;
        result = flags != 0;
    }
    return result;
}
void stage_update_day_night_class_forms(s32 mode)
{
    u8 old_values[2];
    u8 new_values[2];
    s32 entry, side, index, slot, group_index;
    u8 *character_bytes;
    SquadRecord *source, *cursor;
    LegionRecord *group;
    MapUnit *unit;
    /* Real scalar phases keep the first reset sentinel and later record
     * address in one saved register; a pointer-copy alias loses that allocation. */
    u32 word_work;

    if (mode != 0) {
        if (mode == 1) {
            old_values[0] = 0x60;
            new_values[0] = 0x5F;
            old_values[1] = 0x2B;
            new_values[1] = 0x2C;
        } else if (mode == 3) {
            old_values[0] = 0x60;
            new_values[0] = 0x5F;
            old_values[1] = 0x2C;
            new_values[1] = 0x2B;
        } else if ((u32)(g_stage_clock_hour - 6) < 12) {
            old_values[0] = 0x60;
            new_values[0] = 0x5F;
            old_values[1] = 0x2B;
            new_values[1] = 0x2C;
        } else {
            old_values[0] = 0x5F;
            new_values[0] = 0x60;
            old_values[1] = 0x2C;
            new_values[1] = 0x2B;
        }
    } else {
        old_values[0] = 0x5F;
        new_values[0] = 0x60;
        old_values[1] = 0x2C;
        new_values[1] = 0x2B;
    }
    /* Update the class IDs in the 0x38-byte table and refresh their source units. */
    entry = 1;
    word_work = (u32)-1;
    for (; entry < 100; ++entry) {
        character_bytes = g_player_character_records + entry * 56;
        for (side = 0; side < 2; ++side) {
            if (!character_bytes[0x11])
                continue;
            if (character_bytes[0x12] != old_values[side])
                continue;
            character_bytes[0x12] = new_values[side];
            if (side == 0)
                character_bytes[0x11] = new_values[0];
            index = 0;
            cursor = g_squad_records;
            for (; index < 30; ++index, cursor++) {
                source = cursor;
                slot = 0;
                if (source->flags) {
                    for (; slot < 5; ++slot) {
                        if (FIELD(source, u8, slot + 2) == entry)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            if (index == 30)
                continue;
            unit = g_map_unit_ptrs[index];
            source->field_18 = stage_squad_get_movement_type((u8 *)source);
            if (mode < 3)
                unit->unit_kind = source->field_18;
            group_index = 0;
            { LegionRecord *group_cursor = g_legion_records;
            for (; group_index < 10; ++group_index, group_cursor++) {
                group = group_cursor;
                slot = 0;
                if (group->flags) {
                    for (; slot < 5; ++slot) {
                        if (FIELD(group, u8, slot + 2) == index)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            }
            if (group_index != 10)
                group->move_type = stage_legion_get_movement_type((u8 *)group);
            if (mode == 3)
                continue;
            if (!(source->flags & 4))
                continue;
            {
            s32 side_active = side != 0;
            u32 flags = unit->flags;
            if (!(flags & 0x40)) {
                /* An explicit result preserves the bitwise test before inversion. */
                s32 active = (side_active != 0) & (mode != 0);
                if (active == 0)
                    goto secondary_mode;
                goto reset_primary;
            } else if ((side_active != 0) & (mode != 0)) {
                s32 member_index = 0;
                if (flags & 0x80) {
reset_primary:
                    func_0010746C(unit);
                    unit->word_24 = 0;
                    unit->bytes_90[2] = 0;
                    unit->bytes_90[1] = 0;
                    unit->words_7c[1] = word_work;
                    unit->words_7c[2] = word_work;
                    unit->flags &= ~0x2000U;
                    if (mode < 2)
                        unit->word_78 |= 0x80000;
                    if (unit->flags & 0x1000) {
                        unit->flags &= ~0x1000U;
                        FIELD(unit, u32, 0xAC) = 0;
                        FIELD(unit, u32, 0xB0) = 0;
                        unit->bytes_b4[0] = 0;
                    }
                } else {
                    u32 sentinel = 0xFF;
                    for (; member_index < 5; ++member_index) {
                        u32 source_index = FIELD(group, u8, member_index + 2);
                        if (source_index != sentinel) {
                            MapUnit *member = g_map_unit_ptrs[source_index];
                            func_0010746C(member);
                            member->word_24 = 0;
                            member->bytes_90[2] = 0;
                            member->bytes_90[1] = 0;
                            member->words_7c[1] = word_work;
                            member->words_7c[2] = word_work;
                            if (member->flags & 0x1000) {
                                member->flags &= ~0x1000U;
                                FIELD(member, u32, 0xB0) = 0;
                                member->bytes_b4[0] = 0;
                            }
                        }
                    }
                    if (mode < 2)
                        unit->word_78 |= 0x80000;
                }
                goto after_primary;
            }
secondary_mode:
            if ((side_active != 0) & (mode == 0)) {
                unit->word_78 |= 0x02000000;
            }
after_primary:;
            }
            if (mode < 2) {
                if (unit->flags & 0x10) {
                    func_801F6C48(unit);
                    if ((!(unit->flags & 0x40)) & (mode == 0)) {
                        if (!value_present(unit) || flag_present(unit)) {
                            func_0010746C(unit);
                            unit->bytes_90[2] = 0;
                            unit->bytes_90[1] = 0;
                            unit->words_7c[1] = word_work;
                            unit->words_7c[2] = word_work;
                            unit->flags &= ~0x800000U;
                            unit->flags &= ~0x2000U;
                            unit->flags |= 0x02000000;
                        }
                    }
                }
            }
        }
    }
    if (mode == 3)
        return;
    /* Apply the corresponding class updates to the 0x34-byte table. */
    for (entry = 1; entry < 100; ++entry) {
        word_work = (u32)(g_scenario_character_records + entry * 52);
        for (side = 0; side < 2; ++side) {
            if (!FIELD(word_work, u8, 0x11))
                continue;
            if (FIELD(word_work, u8, 0x12) != old_values[side])
                continue;
            if (FIELD(word_work, u8, 0x11) == FIELD(word_work, u8, 0x12))
                FIELD(word_work, u8, 0x11) = new_values[side];
            FIELD(word_work, u8, 0x12) = new_values[side];
            index = 30;
            /* Indexed source form retains the observed base-plus-750 setup. */
            for (; index < 50; ++index) {
                source = &g_squad_records[index];
                slot = 0;
                if (source->flags) {
                    for (; slot < 5; ++slot) {
                        if (FIELD(source, u8, slot + 2) == entry)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            if (index == 50)
                continue;
            unit = g_map_unit_ptrs[index];
            source->field_18 = stage_squad_get_movement_type((u8 *)source);
            unit->unit_kind = source->field_18;
            group_index = 0;
            { LegionRecord *group_cursor = g_legion_records;
            for (; group_index < 10; ++group_index, group_cursor++) {
                group = group_cursor;
                slot = 0;
                if (group->flags) {
                    for (; slot < 5; ++slot) {
                        if (FIELD(group, u8, slot + 2) == index)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            }
            if (group_index != 10)
                group->move_type = stage_legion_get_movement_type((u8 *)group);
            if (!(source->flags & 4))
                continue;
            if (mode < 2) {
                if (unit->flags & 0x10)
                    func_801F6C48(unit);
            }
        }
    }
}
