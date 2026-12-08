#include "game/character_record.h"

extern int rand(void);

/*
 * These helpers mirror the small class-record lookup functions defined earlier
 * in the same translation unit (class_get_element, class_get_base_luck, class_get_base_alignment,
 * class_get_body_code, and class_resolve_history_at_level), which the retail compiler inlined here.
 */
static inline u8 get_class_body_code(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].body_code;
    }
    return g_class_records[secondary_class_id].body_code;
}

static inline u8 get_class_element(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].element;
    }
    return g_class_records[secondary_class_id].element;
}

static inline u8 get_class_base_alignment(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].base_alignment;
    }
    return g_class_records[secondary_class_id].base_alignment;
}

static inline u8 get_class_base_luck(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].base_luck;
    }
    return g_class_records[secondary_class_id].base_luck;
}

static inline u8 get_growth_class(u8 primary_class_id, u8 secondary_class_id, u8 level)
{
    u8 class_id;

    if (g_class_records[primary_class_id].related_class_id != secondary_class_id) {
        class_id = secondary_class_id;
    } else {
        class_id = primary_class_id;
    }

    if (g_class_records[class_id].first_history_level_cutoff != 0xFF &&
        level < g_class_records[class_id].first_history_level_cutoff) {
        class_id = g_class_records[class_id].first_history_class_id;
    } else if (g_class_records[class_id].second_history_level_cutoff != 0xFF &&
               level < g_class_records[class_id].second_history_level_cutoff) {
        class_id = g_class_records[class_id].second_history_class_id;
    }

    return class_id;
}

/* Initialize character stats at level one and replay class growth to the requested level. */
void character_init_stats_to_level(CharacterRecord *character, int target_level)
{
    u8 primary_class_id;
    u8 secondary_class_id;
    u8 starting_class_id;
    u8 body_code;
    u8 class_element;
    int level;
    CharacterClassRecord *starting_class;

    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;

    starting_class_id = get_growth_class(primary_class_id, secondary_class_id, 1);

    body_code = get_class_body_code(starting_class_id, starting_class_id);
    if (body_code == 3) {
        character->gender = 0;
    } else if (body_code == 4) {
        character->gender = rand() & 1;
    } else {
        character->gender = body_code;
    }

    /* Seed the level-one stats from the starting class in the character's history. */
    starting_class = &g_class_records[starting_class_id];
    character->max_hp = starting_class->base_max_hp;
    character->strength = starting_class->base_strength;
    character->vitality = starting_class->base_vitality;
    character->intelligence = starting_class->base_intelligence;
    character->mentality = starting_class->base_mentality;
    character->agility = starting_class->base_agility;
    character->dexterity = starting_class->base_dexterity;

    class_element = get_class_element(primary_class_id, secondary_class_id);
    if (class_element == 0xFF) {
        character->element = (rand() % 4) + 1;
    } else {
        character->element = class_element;
    }

    character->alignment = get_class_base_alignment(primary_class_id, secondary_class_id);
    character->level = 1;

    /* Replay each level-up under the historical growth class, then restore the original class IDs. */
    for (level = 1; level < (u8)target_level; level++) {
        u8 growth_class_id = get_growth_class(primary_class_id, secondary_class_id, level);

        character->secondary_class_id = growth_class_id;
        character->primary_class_id = growth_class_id;
        character_apply_level_up(character);
    }

    character->hp = character->max_hp;
    character->primary_class_id = primary_class_id;
    character->secondary_class_id = secondary_class_id;
    character->luck = get_class_base_luck(primary_class_id, secondary_class_id);
}
