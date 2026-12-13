/*
 * Build the second battle side from a scenario template or a single class ID.
 *
 * battle_build_side_one_squad_from_template reads a packed 0x23 byte record, resets the
 * scenario characters and soldier pool, and points g_battle_side1_source at
 * g_squad_records[30]. func_0023B048 instead reuses the pool and searches for a squad from
 * 49 down to 30. Both paths use character_build_from_class for character rows.
 *
 * To tune template levels, adjust the highest member level calculation and the signed byte
 * at +1 of each group in RESOLVE_SOURCE. Change the two equipment pairs at +2 and +4 for
 * category overrides. Keep the first member a character and limit the template to five
 * occupied positions. For single member encounters, see the +15 level adjustment and
 * positions 7 and 4 in func_0023B048.
 */

#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/boot_archive_record.h"
#include "game/boot_memory_copy.h"
#include "game/character_record.h"
#include "game/class_entry.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"
#include "game/record_name_selection.h"

/* Points to &g_class_records[0].movement_type (+0x2C view used by the retail compiler). */
extern ClassEntry D_80187C40[];
extern ResourceArchiveTemplate D_801D16B0;
extern u8 D_80193670;
extern u8 D_80193671;
extern u8 D_80193672;
extern u8 D_801936A8;
extern u16 D_80197B60;
extern u8 D_80193BD3[][0x38];
extern u8 D_80195593[];
extern u16 D_80195576;
extern u16 D_801953F2;
extern u8 D_801955A5;
extern u8 D_801936AC;
extern u8 D_801936E0;
extern u8 D_801936A7;

u8 *lib_strcpy(u8 *destination, const u8 *source);
u8 class_get_body_code(s32 primary_class_id, s32 secondary_class_id);
int rand(void);
void *resource_dma_read(void *destination, u32 key);
u32 resource_read_header_size(u32 key);
void *resource_free(void *resource);
void memset_00023780(void *destination, s32 count);
void story_event_reload_programs(void);
s32 func_0004813C(s32 value);
void story_event_free_programs(void);

/* === Scenario character construction === */

/* Build a 0x34-byte character from class defaults and optional overrides. */
/*
 * Initialize a scenario row for class_id at the low byte of target_level. Apply the two
 * equipment overrides in order before growth, then assign the name and update gender. The
 * character pointer must belong to g_scenario_character_records.
 */
void character_build_from_class(CharacterRecord *character, u32 class_id, s32 target_level,
                                u32 first_equipment_override, u32 second_equipment_override)
{
    /*
     * ClassEntry starts at +0x2C, so +0x19 reads the related ID at +0x45 of the full row.
     * This lookup uses the full class_id.
     */
    u32 secondary_class_id = D_80187C40[class_id].related_class_19;
    u8 equipment_category;
    u32 body_code;

    /* A zero related ID makes both stored class IDs equal to the requested class. */
    if (secondary_class_id == 0) {
        secondary_class_id = class_id;
    }
    lib_strcpy(character->name, class_get_name((u8)class_id, (u8)secondary_class_id));
    character->primary_class_id = class_id;
    character->secondary_class_id = secondary_class_id;
    character->level = target_level;
    /*
     * Write the four defaults before replaying growth. Nonzero gear will persist even on
     * steps that use another historical class.
     */
    character->equipment_slot_0 = class_get_default_equipment_slot_0((u8)class_id, (u8)secondary_class_id);
    character->equipment_slot_1 = class_get_default_equipment_slot_1((u8)class_id, (u8)secondary_class_id);
    character->equipment_slot_2 = class_get_default_equipment_slot_2((u8)class_id, (u8)secondary_class_id);
    character->equipment_slot_3 = class_get_default_equipment_slot_3((u8)class_id, (u8)secondary_class_id);

    /*
     * Each nonzero override replaces every slot with the same equipment category. Even a
     * slot containing ID zero participates in the comparison.
     */
    if (first_equipment_override != 0) {
        equipment_category = equipment_get_category((u16)first_equipment_override);
        if (equipment_get_category(character->equipment_slot_0) == equipment_category) {
            character->equipment_slot_0 = first_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_1) == equipment_category) {
            character->equipment_slot_1 = first_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_2) == equipment_category) {
            character->equipment_slot_2 = first_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_3) == equipment_category) {
            character->equipment_slot_3 = first_equipment_override;
        }
    }
    /* Compare against the updated slots. A second override of the same category wins. */
    if (second_equipment_override != 0) {
        equipment_category = equipment_get_category((u16)second_equipment_override);
        if (equipment_get_category(character->equipment_slot_0) == equipment_category) {
            character->equipment_slot_0 = second_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_1) == equipment_category) {
            character->equipment_slot_1 = second_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_2) == equipment_category) {
            character->equipment_slot_2 = second_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_3) == equipment_category) {
            character->equipment_slot_3 = second_equipment_override;
        }
    }
    /*
     * Pass only the low byte of target_level. For example, -1 becomes 255, then the level
     * routine stops increasing stats at 99. Zero starts and ends at level 1.
     */
    character_init_stats_to_level(character, (u8)target_level);
    /* Mode 1 replaces the class name. Random names use the gender from initialization. */
    character_assign_name(1, character - g_scenario_character_records);
    /*
     * Recompute gender from the final class pair after naming. Code 3 writes zero, code 4
     * draws a new bit, and all other codes pass through.
     */
    body_code = class_get_body_code((u8)class_id, (u8)secondary_class_id);
    if (body_code == 3) {
        character->gender = 0;
    } else if (body_code == 4) {
        character->gender = rand() & 1;
    } else {
        character->gender = body_code;
    }
}

/* === Template groups and member allocation === */

/*
 * Each group begins with a class byte, a signed level adjustment and two equipment IDs
 * stored high byte first. For classes other than 1, add the adjustment to base_level and
 * build the first free character starting at row 1. D_801955A5 is row 1's primary ID.
 * Store the chosen character index in result.
 *
 * Kind 1 ignores the adjustment and overrides. Find the first soldier with bit 0 clear,
 * fill HP, set status to 1 and set result to index + 100. Both pool counts stay unchanged.
 * Both searches require a free entry. Even a soldier scan that reaches 120 proceeds to the
 * write.
 */
/* Every optional source count constructs another output index. */
#define RESOLVE_SOURCE(group, kind, base_level, result) { \
    s32 target_level; \
    u32 first_equipment_override, second_equipment_override; \
    u32 high_b, low_a, low_b; \
    u32 shifted_a, shifted_b; \
    s32 kind_value; \
    high_a = (group)[2]; \
    level_offset = (s8)(group)[1]; \
    high_b = (group)[4]; \
    low_a = (group)[3]; \
    low_b = (group)[5]; \
    kind_value = (kind); \
    shifted_a = high_a << 8; \
    shifted_b = high_b << 8; \
    target_level = level_offset + (base_level); \
    second_equipment_override = shifted_b + low_b; \
    first_equipment_override = shifted_a + low_a; \
    if (kind_value == 1) { \
        u32 free_index = 0; \
        while (free_index < 0x78 && (g_scenario_soldier_pool.status_flags[free_index] & 1)) { \
            free_index++; \
        } \
        g_scenario_soldier_pool.hp[free_index] = D_801953F2; \
        g_scenario_soldier_pool.status_flags[free_index] = 1; \
        (result) = (s32)free_index + 0x64; \
    } else { \
        CharacterRecord *character = &g_scenario_character_records[1]; \
        if (D_801955A5 != 0) { \
            do { character++; } while (character->primary_class_id != 0); \
        } \
        character_build_from_class(character, kind_value, target_level, \
                      first_equipment_override, second_equipment_override); \
        (result) = (s32)(character - g_scenario_character_records); \
    } \
}

/*
 * A nonzero position at group[field] creates a fresh member. Store its ID in
 * members[output_count] at +2 and the position minus one in positions[output_count] at +7.
 * Zero skips the entry without advancing the output index.
 */
#define EMIT_OPTION(group, kind, field, base_level, output_count) { \
    if ((group)[field] != 0) { \
        s32 selected_index; \
        RESOLVE_SOURCE((group), (kind), (base_level), selected_index); \
        *(output + (output_count) + 2) = (u8)selected_index; \
        *(output + (output_count) + 7) = (u8)((group)[field] - 1); \
        (output_count)++; \
    } \
}

/* === Side one from the archive === */

/* Load a scenario record and construct its selected character entries. */
/*
 * Leave an existing side one selection of squad 30 untouched. Otherwise load the selected
 * template, rebuild the scenario pools and populate squad 30 using the highest eligible
 * level on side zero as the base, capped at 99.
 */
void battle_build_side_one_squad_from_template(void)
{
    u8 record[0x23];
    ResourceArchiveInput first;
    ResourceArchiveRequest second;
    u32 *link;
    u32 inner_key;
    s32 record_index;
    s32 base_level;
    s32 highest_member_level;
    s32 selected_index;
    u32 i;
    u8 *group;
    u8 *scan_row;
    u8 selector = D_80193672;
    BattleSideSource *state;
    u8 *output = (u8 *)&g_squad_records[30];
    /* Share these actual byte values across constructor sites. GCC 2.7.2
     * otherwise swaps the adjustment and low-byte temporaries. Keep each
     * site's kind, shifts and sums single-set to preserve the schedule. */
    s32 level_offset;
    u32 high_a;

    /*
     * Combine the two selector bytes high first. Any nonzero override supplies its low 15
     * bits instead, including index zero for 0x8000.
     */
    record_index = (D_80193670 << 8) | D_80193671;
    base_level = 0x63;
    if (D_80197B60 != 0) {
        record_index = D_80197B60 & 0x7FFF;
    }
    state = &g_battle_side1_source;
    if (state->squad_index == 0x1E) {
        return;
    }

    first = D_801D16B0.input;
    second = D_801D16B0.request;
    /* The first word of resource 0x021AE74C gives the inner archive key. */
    link = (u32 *)resource_dma_read(0, 0x021AE74C);
    inner_key = *link;
    resource_free(link);
    first.size = resource_read_header_size(inner_key);
    first.buffer = (u8 *)resource_dma_read(0, inner_key);
    /*
     * Request record zero, then index the returned buffer in 0x23 byte units. The caller
     * must select a complete template in that buffer.
     */
    second.record_index = 0;
    boot_resource_archive_load_many(&first, &second, 1);
    resource_free(first.buffer);
    memcpy_aligned(record, second.buffer + record_index * 0x23, 0x23);
    resource_free(second.buffer);
    group = record;

    state->squad_index = 0x1E;
    highest_member_level = 0;
    scan_row = (u8 *)&g_squad_records[g_battle_side0_source.squad_index];
    /*
     * Scan the five side zero members at +2. IDs 1 to 99 read the player level at +0x13
     * with stride 0x38. Soldier IDs and zero contribute nothing.
     */
    for (i = 0; i < 5; i++) {
        u8 value = *(scan_row + i + 2);
        if (value != 0 && value < 0x64) {
            u8 candidate = D_80193BD3[value][0];
            if (highest_member_level < candidate) {
                highest_member_level = candidate;
            }
        }
    }
    /* The base is min(99, highest eligible level), or zero with no eligible member. */
    if ((u32)highest_member_level < (u32)base_level) {
        base_level = highest_member_level;
    }

    i = 0;
    /* Clear 99 rows of 0x34 bytes and the 0x16C byte pool. Both counts start at 120. */
    memset_00023780(g_scenario_character_records, 0x141C);
    memset_00023780(&g_scenario_soldier_pool, 0x16C);
    g_scenario_soldier_pool.total_count = 0x78;
    g_scenario_soldier_pool.reserve_count = 0x78;
    /*
     * Class 1 in scenario row zero supplies the pool maximum. Soldiers share that HP even
     * when their template groups specify different level offsets.
     */
    character_build_from_class(&g_scenario_character_records[0], 1, base_level, 0, 0);
    D_801953F2 = D_80195576;
    memset_00023780(output, 0x19);

    /*
     * The main group at +0x00 always emits a member. Its position byte at +0x06 counts
     * from 1. Zero here becomes 0xFF.
     */
    RESOLVE_SOURCE(group, group[0], base_level, selected_index);
    *(output + i + 2) = (u8)selected_index;
    /*
     * Write status 0x02 at character offset +0x33 for the leader. This unconditional
     * character access requires a character index even though the allocator also accepts
     * kind 1.
     */
    D_80195593[(u8)selected_index * 0x34] = 2;
    /* Set squad flags to 0x81 and copy D_80193672 into field_0C. */
    output[1] = 0x81;
    output[0xC] = selector;
    *(output + i + 7) = (u8)(group[6] - 1);

    i++;
    /*
     * Optional groups need a nonzero class and emit once per nonzero position. Group +0x07
     * uses bytes +0x0D through +0x0F. Allow at most four extra members in total. Index 5
     * would overwrite positions[0] and field_0C.
     */
    group += 7;
    if (group[0] != 0 && (group[6] != 0 || group[7] != 0 || group[8] != 0)) {
        EMIT_OPTION(group, group[0], 6, base_level, i);
        EMIT_OPTION(group, group[0], 7, base_level, i);
        EMIT_OPTION(group, group[0], 8, base_level, i);
    }
    /*
     * Group +0x10 uses positions +0x16 through +0x18. The remaining bytes +0x19 through
     * +0x22 are copied but unused here.
     */
    group += 9;
    if (group[0] != 0 && (group[6] != 0 || group[7] != 0 || group[8] != 0)) {
        EMIT_OPTION(group, group[0], 6, base_level, i);
        EMIT_OPTION(group, group[0], 7, base_level, i);
        EMIT_OPTION(group, group[0], 8, base_level, i);
    }

    /*
     * Only clash descriptor bit 0x08 runs the story program sequence. An index override
     * alone leaves it untouched.
     */
    if (g_battle_clash_descriptor.flags & 8) {
        D_801936A8 = 0x44;
        story_event_reload_programs();
        func_0004813C(8);
        story_event_free_programs();
    }
}

#undef EMIT_OPTION
#undef RESOLVE_SOURCE

/* === Single member squad === */

/*
 * Use the previous side one squad index as a class ID, select a squad and write the new
 * member into slot 1. Class ID 1 uses the existing soldier pool. Other IDs build a
 * character at the adjusted D_801936AC level with no equipment overrides.
 */
void func_0023B048(void)
{
    int previous_group = g_battle_side1_source.squad_index;
    int level = D_801936AC;
    unsigned group;
    unsigned index;
    int member_index;
    SquadRecord *squad;
    CharacterRecord *character;

    /*
     * Scan backward for a clear bit 0. If every candidate is occupied, the loop ends at 29
     * and the code still clears that squad.
     */
    for (group = 49; group >= 30; group--) {
        if (!(g_squad_records[group].flags & 1))
            break;
    }
    /* Both tests must pass for the +15 character level bonus and position 7. */
    if (D_801936E0 && D_801936A7 == 63)
        level += 15;
    g_battle_side1_source.squad_index = group;
    squad = &g_squad_records[(u8)group];
    memset_00023780(squad, sizeof(*squad));
    squad->flags = 0x81;
    if (previous_group == 1) {
        /*
         * Use the first free soldier and the existing maximum HP. A full pool leaves index
         * 120 at the write, outside the array.
         */
        for (index = 0; index < 120; index++)
            if (!(g_scenario_soldier_pool.status_flags[index] & 1))
                break;
        g_scenario_soldier_pool.hp[index] = D_801953F2;
        g_scenario_soldier_pool.status_flags[index] = 1;
        member_index = index + 100;
    } else {
        /* Reserve row zero by starting at 1. A free character has a zero primary class. */
        for (character = g_scenario_character_records + 1; character->primary_class_id; character++)
            ;
        character_build_from_class(character, previous_group, level, 0, 0);
        member_index = character - g_scenario_character_records;
    }
    squad->members[1] = member_index;
    /* These positions are stored directly. There is no template position conversion. */
    if (D_801936E0 && D_801936A7 == 63)
        squad->positions[1] = 7;
    else
        squad->positions[1] = 4;
}
