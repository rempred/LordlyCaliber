#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/scenario_1b_scene.h"

void *resource_alloc(u32);
u32 resource_read_header_size(u32);
void *resource_dma_read(void *, u32);
void bzero(void *, s32);
s32 map_unit_squad_has_item(void *, s32);

/* Loads the class transformation-eligibility flags table, counts fallen player
 * characters eligible for Angel Knight / Zombie rolls, and populates the
 * 128-bit Mastaba's Barrier protection mask for squad members carrying it. */
u8 scenario_end_prepare_fallen_transformations(void)
{
    s32 member, squad;
    u8 eligible_count;

    g_scenario_end_class_flags = resource_alloc(resource_read_header_size(CLASS_FLAGS_RESOURCE_OFFSET));
    resource_dma_read(g_scenario_end_class_flags, CLASS_FLAGS_RESOURCE_OFFSET);

    member = 1;
    eligible_count = 0;
    for (; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        u8 primary_class = g_player_character_records[member].record.primary_class_id;
        u8 secondary_class = g_player_character_records[member].record.secondary_class_id;
        /* Bitwise & preserves KMC GCC's branchless sltiu/sltu/and sequence. */
        if (((g_player_character_records[member].record.hp == 0) & (primary_class != CLASS_ID_NONE)) &&
            (g_scenario_end_class_flags[primary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE) &&
            (g_scenario_end_class_flags[secondary_class - 1] & CLASS_FLAG_TRANSFORM_ELIGIBLE)) {
            eligible_count++;
        }
    }

    bzero(g_scenario_end_mastaba_protected_mask, sizeof(g_scenario_end_mastaba_protected_mask));
    for (member = 1; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        for (squad = 0; squad < SQUAD_RECORD_COUNT; squad++) {
            s32 slot;
            for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; slot++) {
                if (g_squad_records[squad].members[slot] == member) {
                    if (map_unit_squad_has_item(g_map_unit_ptrs[squad], ITEM_ID_MASTABAS_BARRIER)) {
                        /* KMC emits a 32-bit sllv here; on R4300, shift counts 32..63 wrap within the word
                         * and the signed cast sign-extends bit 31 into the upper half of the 64-bit mask. */
                        g_scenario_end_mastaba_protected_mask[member / 64] |= (s32)(1U << (member % 64));
                    }
                    goto next_member;
                }
            }
        }
    next_member:;
    }

    return eligible_count;
}
