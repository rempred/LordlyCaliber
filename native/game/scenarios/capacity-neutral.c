#include "enemy-capacity.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/battle_clash.h"
#include "game/battle_roster_types.h"

#ifdef LC_CAPACITY_CUSTOM
#include "custom.h"
#endif

extern unsigned short lc_enemy_soldier_max_hp;
extern void lc_capacity_clear(void *data, int size);
extern void lc_capacity_create_record(void *record, unsigned int class_id,
    unsigned int level, unsigned int equipment_a, unsigned int equipment_b);
extern int lc_capacity_original_persuasion(void);
extern unsigned char *lc_capacity_original_talk_target(void);

extern volatile u8 lc_encounter_level, lc_special_encounter, lc_encounter_key, lc_encounter_active;

int lc_capacity_player_count(void)
{
    int id, count = 0;
    for (id = 1; id < PLAYER_CHARACTER_TABLE_COUNT; ++id)
        count += g_player_character_records[id].record.primary_class_id != 0;
    return count;
}

#ifndef LC_CAPACITY_WAVE_A_CORE
void *lc_capacity_talk_target(void)
{
#ifdef LC_CAPACITY_CUSTOM
    if (lc_custom_state.active && lc_custom_state.talk_record)
        return (void *)lc_custom_state.talk_record;
#endif
    return lc_capacity_original_talk_target();
}
#endif

unsigned int lc_capacity_clear_neutral(void)
{
    unsigned int slot, handle, class_id = 0;
    SquadRecord *source = &g_squad_records[LC_NEUTRAL_SOURCE];
    for (slot = 0; slot < 5; ++slot) {
        handle = source->members[slot];
        if (!handle || handle > LC_ENEMY_LAST_HANDLE) continue;
        if (lc_enemy_types[handle] == LC_MEMBER_ORDINARY)
            class_id = g_scenario_character_records[handle].secondary_class_id;
        else if (lc_enemy_types[handle] == LC_MEMBER_SOLDIER) class_id = 1;
        lc_enemy_release(handle);
    }
    lc_capacity_clear(source, sizeof(*source));
    return class_id;
}

#ifndef LC_CAPACITY_WAVE_A_CORE
#ifdef LC_CAPACITY_CUSTOM
static int lc_capacity_custom_materialize(SquadRecord *source, int base_level)
{
    LcCustomState *state = &lc_custom_state;
    u32 available, id, member, count, free_id[5];
    CharacterRecord *record;
    const LcCustomMember *spec;
    if (!state->pending || !state->active) return 0;
    state->pending = 0;
    count = state->profile.member_count;
    if (count < 2 || count > 5) {
        state->active = 0;
        return 0;
    }
    available = 0;
    for (id = 1; id < LC_CUSTOM_CHARACTER_END && available < count; ++id)
        if (lc_enemy_types[id] == LC_MEMBER_FREE) free_id[available++] = id;
    if (available < count) {
        state->active = 0;
        return 0;
    }
    for (member = 0; member < count; ++member) {
        int lvl;
        id = free_id[member];
        lc_enemy_types[id] = LC_MEMBER_ORDINARY;
        record = &g_scenario_character_records[id];
        spec = &state->profile.member[member];
        lvl = base_level + (int)spec->level_offset;
        if (lvl < 1) lvl = 1;
        else if (lvl > 255) lvl = 255;
        lc_capacity_create_record(record, spec->class_id, lvl, spec->equipment_a, spec->equipment_b);
        if (member == 0) record->status_flags |= CHARACTER_STATUS_SQUAD_LEADER;
        source->members[member] = (unsigned char)id;
        source->positions[member] = spec->cell;
    }
    return 1;
}
#endif

/* The old backwards search could choose player source29 when map sources were
 * full. Source60 has independent storage, is saved, and is never authorable.
 * A valid map uses at most150 of254 handles; even a five-member encounter fits.
 */
void lc_capacity_neutral_construct(void)
{
    unsigned int class_id = g_battle_side1_source.squad_index, level = lc_encounter_level, handle;
    unsigned int special = lc_special_encounter && lc_encounter_key == 63;
    SquadRecord *source = &g_squad_records[LC_NEUTRAL_SOURCE];
    lc_capacity_clear_neutral();
    g_battle_side1_source.squad_index = LC_NEUTRAL_SOURCE;
    source->flags = 0x81;
    if (special) level += 15;
#ifdef LC_CAPACITY_CUSTOM
    if (lc_capacity_custom_materialize((SquadRecord *)source, level)) return;
#endif
    handle = lc_enemy_allocate(class_id == 1 ? LC_MEMBER_SOLDIER : LC_MEMBER_ORDINARY);
    /* Never index record0 after a corrupt/exhausted pool. Valid full armies have
     * ample handles; this guard does not claim to cancel a staged encounter. */
    if (!handle) return;
    if (class_id == 1) {
        lc_enemy_soldier_hp[handle] = lc_enemy_soldier_max_hp;
        lc_enemy_soldier_state[handle] = 1;
    } else {
        lc_capacity_create_record(&g_scenario_character_records[handle], class_id, level, 0, 0);
    }
    source->members[1] = (unsigned char)handle;
    source->positions[1] = special ? 7 : 4;
}
#endif

void lc_capacity_neutral_cleanup(void)
{
    unsigned int class_id = lc_capacity_clear_neutral();
    g_battle_side1_source.squad_index = (unsigned char)class_id;
    lc_encounter_active = 0;
}

/* The ordinary deletion helper is also called by scripts which do not detach
 * the member's source reference. Retain its tag until that reference is gone;
 * immediate reuse would make the old squad point to a different character.
 */
void lc_capacity_release_detached(unsigned int pool, unsigned int handle)
{
    unsigned int source, slot;
    if (pool < LC_PLAYER_SOURCES || !handle || handle > LC_ENEMY_LAST_HANDLE) return;
    for (source = LC_PLAYER_SOURCES; source < LC_TOTAL_SOURCES; ++source)
        for (slot = 0; slot < 5; ++slot)
            if (g_squad_records[source].members[slot] == handle) return;
    lc_enemy_release(handle);
}

void lc_capacity_delete_enemy(unsigned int handle)
{
    if (!handle || handle > LC_ENEMY_LAST_HANDLE) return;
    g_scenario_character_records[handle].primary_class_id = 0;
    g_scenario_character_records[handle].secondary_class_id = 0;
    g_scenario_character_records[handle].status_flags = 0;
    lc_capacity_release_detached(LC_PLAYER_SOURCES, handle);
}

unsigned int lc_capacity_find_enemy(unsigned int class_id)
{
    unsigned int handle;
    for (handle = 1; handle <= LC_ENEMY_LAST_HANDLE; ++handle)
        if (lc_enemy_types[handle] == LC_MEMBER_ORDINARY &&
            g_scenario_character_records[handle].primary_class_id == class_id) return handle;
    return 255;
}

#ifndef LC_CAPACITY_WAVE_A_CORE
/* Keep the game's failed-persuasion presentation when no player slot exists.
 * The original recruitment routine otherwise falls back to overwriting slot0.
 * This runs before it reports success, not after a destructive copy begins.
 */
int lc_capacity_persuasion(void)
{
    unsigned int id;
    BattleRosterRecord *target;
    int result = lc_capacity_original_persuasion();
    if (result != 0) return result;
    target = lc_capacity_talk_target();
    if (!target || !target->member_index || target->member_index > LC_ENEMY_LAST_HANDLE ||
        lc_enemy_types[target->member_index] != LC_MEMBER_ORDINARY) {
#ifdef LC_CAPACITY_CUSTOM
        lc_custom_state.persuaded = 0;
#endif
        return 2;
    }
    for (id = 1; id < 100; ++id)
        if (!g_player_character_records[id].record.primary_class_id) return 0;
#ifdef LC_CAPACITY_CUSTOM
    lc_custom_state.persuaded = 0;
#endif
    return 2;
}
#endif

/* Scripted copies retain their enemy originals. Preflight every actual occupied
 * member slot and provide a player ID for that same slot; holes never index an
 * uninitialized halfword. Soldiers require an explicit conversion, so reject
 * them here instead of treating unrelated52-byte storage as a character.
 */
int lc_capacity_transfer_slots(unsigned int source, unsigned short *slots)
{
    unsigned int slot, handle, player = 1;
    unsigned short selected[5];
    if (source < LC_PLAYER_SOURCES || source >= LC_MAP_SOURCE_END) return 0;
    for (slot = 0; slot < 5; ++slot) {
        selected[slot] = 0;
        handle = g_squad_records[source].members[slot];
        if (!handle) continue;
        if (handle > LC_ENEMY_LAST_HANDLE || lc_enemy_types[handle] != LC_MEMBER_ORDINARY) return 0;
        while (player < 100 && g_player_character_records[player].record.primary_class_id) ++player;
        if (player == 100) return 0;
        selected[slot] = (unsigned short)player++;
    }
    for (slot = 0; slot < 5; ++slot) slots[slot] = selected[slot];
    return 1;
}
