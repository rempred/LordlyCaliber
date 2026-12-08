#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/boot_archive_record.h"

#include "game/character_record.h"

extern ResourceArchiveTemplate D_801D16B0;
extern u8 D_80193670, D_80193671, D_80193672;
extern u8 D_801936A8;
extern u16 D_80197B60;
extern u8 D_80193BD3[][0x38];
extern u8 D_80195593[];
extern u16 D_80195576;
extern u16 D_801953F2;
extern u16 D_801953F4[];
extern u8 D_801954E4[];
extern u8 D_80195594[];
extern u8 D_801955A5;
extern u8 D_801974DE[];

extern void *resource_dma_read(void *destination, u32 key);
extern u32 resource_read_header_size(u32 key);
extern void *resource_free(void *resource);
extern void memcpy_aligned(void *destination, const void *source, s32 count);
extern void memset_00023780(void *destination, s32 count);
extern void func_00048294(void);
extern s32 func_0004813C(s32 value);
extern void func_000466f4(void);


/* Every optional source count constructs another output index. */
#define RESOLVE_SOURCE(group, kind, base_level, result) {            \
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
    if (kind_value == 1) {                                                      \
        u32 free_index = 0;                                                 \
        while (free_index < 0x78 && (g_scenario_soldier_pool.status_flags[free_index] & 1)) {         \
            free_index++;                                                   \
        }                                                                   \
        g_scenario_soldier_pool.hp[free_index] = D_801953F2;                               \
        g_scenario_soldier_pool.status_flags[free_index] = 1;                                        \
        (result) = (s32)free_index + 0x64;                                  \
    } else {                                                                \
        CharacterRecord *character = &g_scenario_character_records[1];                                   \
        if (D_801955A5 != 0) {                                              \
            do { character++; } while (character->primary_class_id != 0);                     \
        }                                                                   \
        character_build_from_class(character, kind_value, target_level,                 \
                      first_equipment_override, second_equipment_override);                                   \
        (result) = (s32)(character - g_scenario_character_records);                                  \
    }                                                                       \
}

#define EMIT_OPTION(group, kind, field, base_level, output_count) {           \
    if ((group)[field] != 0) {                                               \
        s32 selected_index;                                                 \
        RESOLVE_SOURCE((group), (kind), (base_level), selected_index);         \
        *(output + (output_count) + 2) = (u8)selected_index;               \
        *(output + (output_count) + 7) = (u8)((group)[field] - 1);          \
        (output_count)++;                                                   \
    }                                                                       \
}

/* Load a scenario record and construct its selected character entries. */
void func_0023A5EC(void)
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
    link = (u32 *)resource_dma_read(0, 0x021AE74C);
    inner_key = *link;
    resource_free(link);
    first.size = resource_read_header_size(inner_key);
    first.buffer = (u8 *)resource_dma_read(0, inner_key);
    second.record_index = 0;
    boot_resource_archive_load_many(&first, &second, 1);
    resource_free(first.buffer);
    memcpy_aligned(record, second.buffer + record_index * 0x23, 0x23);
    resource_free(second.buffer);
    group = record;

    state->squad_index = 0x1E;
    highest_member_level = 0;
    scan_row = (u8 *)&g_squad_records[g_battle_side0_source.squad_index];
    for (i = 0; i < 5; i++) {
        u8 value = *(scan_row + i + 2);
        if (value != 0 && value < 0x64) {
            u8 candidate = D_80193BD3[value][0];
            if (highest_member_level < candidate) {
                highest_member_level = candidate;
            }
        }
    }
    if ((u32)highest_member_level < (u32)base_level) {
        base_level = highest_member_level;
    }

    i = 0;
    memset_00023780(g_scenario_character_records, 0x141C);
    memset_00023780(&g_scenario_soldier_pool, 0x16C);
    g_scenario_soldier_pool.total_count = 0x78;
    g_scenario_soldier_pool.reserve_count = 0x78;
    character_build_from_class(&g_scenario_character_records[0], 1, base_level, 0, 0);
    D_801953F2 = D_80195576;
    memset_00023780(output, 0x19);

    RESOLVE_SOURCE(group, group[0], base_level, selected_index);
    *(output + i + 2) = (u8)selected_index;
    D_80195593[(u8)selected_index * 0x34] = 2;
    output[1] = 0x81;
    output[0xC] = selector;
    *(output + i + 7) = (u8)(group[6] - 1);

    i++;
    group += 7;
    if (group[0] != 0 && (group[6] != 0 || group[7] != 0 || group[8] != 0)) {
        EMIT_OPTION(group, group[0], 6, base_level, i);
        EMIT_OPTION(group, group[0], 7, base_level, i);
        EMIT_OPTION(group, group[0], 8, base_level, i);
    }
    group += 9;
    if (group[0] != 0 && (group[6] != 0 || group[7] != 0 || group[8] != 0)) {
        EMIT_OPTION(group, group[0], 6, base_level, i);
        EMIT_OPTION(group, group[0], 7, base_level, i);
        EMIT_OPTION(group, group[0], 8, base_level, i);
    }

    if (g_battle_clash_descriptor.flags & 8) {
        D_801936A8 = 0x44;
        func_00048294();
        func_0004813C(8);
        func_000466f4();
    }
}

#undef EMIT_OPTION
#undef RESOLVE_SOURCE
