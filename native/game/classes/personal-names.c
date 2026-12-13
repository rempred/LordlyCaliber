/* Adapted from accepted character_assign_name.c (formerly func_00041c20.c).
 * A null identity-name pointer uses the original random-name resource, retry
 * and duplicate-name rules. */
#include "personal_names_config.h"
#include "game/character_record.h"

typedef struct { u32 key[3]; } ResourceKeys;

#ifdef LC_CAPACITY
extern u8 lc_enemy_types[];
#endif
extern ResourceKeys g_name_resources;
extern char *g_identity_names[];

extern u8 *resource_load_decompressed(u32 key);
extern s32 rand(void);
extern void clear_name(void *destination, s32 size);
extern char *copy_name(char *destination, const char *source);
extern s32 compare_names(const char *first, const char *second);
extern void resource_free(void *resource);

typedef struct {
    u8 marker, version, reserved[2];
    u32 count;
    u8 names[1];
} ExpandedNamePool;

static inline CharacterRecord *character_at(u8 mode, int index)
{
    return mode ? &g_scenario_character_records[index] : &g_player_character_records[index].record;
}

void character_assign_name(u8 mode, u8 record_index)
{
    CharacterRecord *record = character_at(mode, record_index);
    const char *fixed = g_identity_names[record->primary_class_id];
    int attempts = 32;
    int count = mode ? LC_ENEMY_COUNT : PLAYER_CHARACTER_TABLE_COUNT;
    if (fixed) {
        copy_name((char *)record->name, fixed);
        return;
    }
    while (attempts--) {
        u8 *pool = resource_load_decompressed(g_name_resources.key[record->gender]);
        u8 *chosen = pool;
        int name_count = 256, skip, candidate;
        if (!pool[0]) {
            ExpandedNamePool *expanded = (ExpandedNamePool *)pool;
            name_count = expanded->count;
            chosen = expanded->names;
        }
        skip = rand() % name_count;
        while (skip--)
            while (*chosen++) {}
        clear_name(record->name, sizeof(record->name));
        copy_name((char *)record->name, (const char *)chosen);
        resource_free(pool);
        if (mode > 1)
            return;
        for (candidate = 1; candidate < count; ++candidate) {
            CharacterRecord *other = character_at(mode, candidate);
#ifdef LC_CAPACITY
            if (mode && lc_enemy_types[candidate] != 1)
                continue;
#endif
            if (other != record && other->primary_class_id &&
                !compare_names((const char *)record->name, (const char *)other->name))
                break;
        }
        if (candidate == count)
            return;
    }
}
