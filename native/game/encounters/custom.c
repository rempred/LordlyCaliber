#include "custom.h"
#include "game/battle_clash.h"
#include "game/battle_scene.h"
#include "rewards.h"
#ifndef LC_POOL_SLOTS
#define LC_POOL_SLOTS 10
#define LC_POOL_PAIRS 0U
#endif

static int lc_custom_battle_active(void)
{
    LcCustomState *state = &lc_custom_state;
    if (!state->active) return 0;
    if (!(g_battle_clash_descriptor.flags & 0x40)) {
        state->pending = 0;
        state->active = 0;
        state->persuaded = 0;
        state->talk_record = 0;
        return 0;
    }
    return 1;
}

/* A direct ROM index has 256 keys by the exported pool count, one source offset each.
 * Zero keeps the retail pair. The loaded profile is shared by the encounter's
 * materializer, card, battle controls and final reward; no library is resident. */
u32 lc_custom_select(u32 retail_class, u32 pool, u32 pair_index)
{
    u32 slot, source, key, id, available;
    LcCustomState *state = &lc_custom_state;
    state->pending = 0;
    state->active = 0;
    state->persuaded = 0;
    state->talk_record = 0;
    if (pool < 1 || pool > 45) return retail_class;
    if (pair_index >= LC_POOL_SLOTS * 2) return retail_class;
    slot = pair_index / 2;
#if LC_POOL_SLOTS > 10
    /* Read the selected byte from an aligned cartridge word. The final table
     * word is padded by export. Pair parity preserves the original RNG choice. */
    {
        u32 address = LC_POOL_PAIRS + (pool - 1) * LC_POOL_SLOTS * 2 + pair_index;
        u32 word;
        lc_dma_read(address & ~3U, &word, 4);
        retail_class = (word >> ((3 - (address & 3)) * 8)) & 255;
    }
#endif
    key = lc_staged_scenario;
    lc_dma_read((u32)lc_custom_index + (key * LC_POOL_SLOTS + slot) * 4, &source, 4);
    if (source == 0) return retail_class;
    lc_dma_read(source, &state->profile, sizeof(LcCustomProfile));
    if (state->profile.enabled != 1 || state->profile.member_count < 2 ||
        state->profile.member_count > 5 || state->profile.runtime_key != key ||
        state->profile.terrain_slot != slot || state->profile.member[0].class_id < 2)
        return retail_class;
    /* Refuse this encounter before the dispatcher stages its transition. Never
     * fall back to a single creature when an authored squad does not fit. The
     * original source allocator otherwise overwrites unchecked player slot 29. */
    available = 0;
    for (id = 1; id < LC_CUSTOM_CHARACTER_END && available < state->profile.member_count; ++id)
#ifdef LC_ENEMY_CAPACITY
        if (lc_enemy_types[id] == LC_MEMBER_FREE) ++available;
#else
        if (!g_scenario_character_records[id].primary_class_id) ++available;
#endif
    if (available < state->profile.member_count) return 0;
#ifndef LC_ENEMY_CAPACITY
    for (id = 30; id < 50; ++id)
        if (!(g_squad_records[id].flags & 1)) break;
    if (id == 50) return 0;
#endif
    state->pending = 1;
    state->active = 1;
    return state->profile.member[0].class_id;
}

/* Preflight every slot before constructing a squad. Slot zero is reserved. */
int lc_custom_materialize(SquadRecord *source, int base_level)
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
#ifdef LC_ENEMY_CAPACITY
        if (lc_enemy_types[id] == LC_MEMBER_FREE) free_id[available++] = id;
#else
        if (!g_scenario_character_records[id].primary_class_id) free_id[available++] = id;
#endif
    if (available < count) {
        state->active = 0;
        return 0;
    }
    for (member = 0; member < count; ++member) {
        int lvl;
        id = free_id[member];
#ifdef LC_ENEMY_CAPACITY
        lc_enemy_types[id] = LC_MEMBER_ORDINARY;
#endif
        record = &g_scenario_character_records[id];
        spec = &state->profile.member[member];
        lvl = base_level + (int)spec->level_offset;
        if (lvl < 1) lvl = 1;
        else if (lvl > 255) lvl = 255;
        character_build_from_class(record, spec->class_id, lvl, spec->equipment_a, spec->equipment_b);
        if (member == 0) record->status_flags |= CHARACTER_STATUS_SQUAD_LEADER;
        source->members[member] = id;
        source->positions[member] = spec->cell;
    }
    return 1;
}

/* A custom outcome consumes exactly one random number, except when
 * persuaded or when the profile has no rewards. The class selector uses
 * the same three-outcome row for either source. */
void lc_read_rewards(u32 rom, RewardRow *row, u32 size)
{
    LcCustomState *state = &lc_custom_state;
    unsigned int i;
    if (!state->active) {
        lc_dma_read(rom, row, size);
        return;
    }
    for (i = 0; i < 3; ++i) {
        row->item[i] = state->profile.reward[i].item;
        row->weight[i] = state->profile.reward[i].weight;
    }
    if (state->persuaded || !(row->weight[0] | row->weight[1] | row->weight[2])) {
        row->item[0] = 0;
        row->weight[0] = 1;
    }
}

u32 lc_roll_reward(void)
{
    LcCustomState *state = &lc_custom_state;
    int skip;
    if (!state->active) return lc_random();
    skip = state->persuaded || !(state->profile.reward[0].weight |
           state->profile.reward[1].weight | state->profile.reward[2].weight);
    state->pending = 0;
    state->active = 0;
    state->persuaded = 0;
    state->talk_record = 0;
    return skip ? 0 : lc_random();
}

extern int func_000ec838(u8 window, u16 text, u16 x, u16 y, u16 target_x, u16 target_y,
                         short packed, u8 flag4, u8 flag8);

void lc_card_message(int window, int text, int x, int y, int tx, int ty, int packed, int a, int b)
{
    func_000ec838(window, (lc_custom_state.pending && lc_custom_state.active) ? 15 : text, x, y, tx, ty, packed, a, b);
}

u8 *lc_card_text(u8 *archive, u32 index)
{
    if (index == 15 && lc_custom_state.pending && lc_custom_state.active) return lc_custom_state.profile.message;
    return archive + ((const u32 *)archive)[index];
}

/* The original scan already selected the first eligible target. Only a later
 * eligible actor prevents Talk here. Return -1 to keep the original behavior,
 * 0 for joined, or 2 for failure without an automatic retreat. */
s32 lc_custom_persuade(BattleRosterRecord *target, u32 index, const BattleRosterRecord *leader)
{
    LcCustomState *state = &lc_custom_state;
    u32 chance, i;
    BattleRosterRecord *actor;
    if (!lc_custom_battle_active() || !state->profile.persuasion) return -1;
    state->persuaded = 0;
    state->talk_record = target;
    for (i = index + 1; i < 20; ++i) {
        actor = lc_actor_at_index(i);
        if (actor && !lc_persuasion_filter_a(actor) && !lc_persuasion_filter_b(actor) &&
            !lc_persuasion_filter_c(actor) && !lc_persuasion_filter_d(actor) &&
            lc_persuasion_eligible(actor)) return 2;
    }
    chance = state->profile.chance;
    if (leader) {
        for (i = 0; i < 3; ++i) {
            if (state->profile.bonus[i].class_id == leader->primary_class_id.bytes.low) {
                chance += state->profile.bonus[i].bonus;
                break;
            }
        }
    }
    if (chance > 100) chance = 100;
    if (!chance || (chance < 100 && lc_persuasion_random() % 100 >= chance)) return 2;
    state->persuaded = 1;
    return 0;
}

/* Preserve the game's integer HP-percentage boundary. Zero threshold or zero
 * maximum HP never retreats. The caller handles the unchanged retail path. */
s32 lc_custom_retreat(const BattleRosterRecord *actor)
{
    u32 hp, maximum, threshold;
    if (!lc_custom_battle_active()) return -1;
    threshold = lc_custom_state.profile.retreat_hp;
    hp = actor->hp;
    maximum = actor->max_hp;
    return threshold && maximum && hp * 100 / maximum <= threshold;
}

extern void *battle_roster_find_first_side_one(void);
extern int battle_get_session_flags(void);
extern u32 battle_command_next_offset(u32 offset);
extern void *resource_dma_read(void *buffer, u32 key);
extern void *resource_free(void *buffer);

void *lc_talk_target(void)
{
    if (lc_custom_battle_active() && lc_custom_state.talk_record)
        return lc_custom_state.talk_record;
    return battle_roster_find_first_side_one();
}

int lc_free_player_slot(void)
{
    int slot;
    for (slot = 1; slot < PLAYER_CHARACTER_TABLE_COUNT; ++slot)
        if (!g_player_character_records[slot].record.primary_class_id) return slot;
    return 0;
}

int lc_talk_result(int result)
{
    if (result || lc_free_player_slot()) return result;
    lc_custom_state.persuaded = 0;
    return 2;
}

typedef struct { u8 id, target_hp, retreat_hp, failure; } PersuasionClass;
typedef struct { u32 header, rows; } PersuasionIndex;

#ifndef LC_PERSUASION_TABLE2_KEY
#define LC_PERSUASION_TABLE2_KEY 0x31D32CU
#endif

void lc_class_values(u8 id, u8 *target, u8 *retreat, u8 *failure)
{
    PersuasionIndex *index = resource_dma_read(0, LC_PERSUASION_TABLE2_KEY);
    const PersuasionClass *row = (const PersuasionClass *)((u8 *)index + index->rows);
    while (row->id != 0xFF && row->id != id) ++row;
    if (target) *target = row->target_hp;
    if (retreat) *retreat = row->retreat_hp;
    if (failure) *failure = row->failure;
    resource_free(index);
}

void lc_action_budget(BattleSceneContext *scene, int cost)
{
    if (lc_custom_battle_active()) {
        if (scene->field_01B0 > 0) scene->field_01B0 = 2;
    } else {
        scene->field_01B0 -= cost;
    }
    if (scene->field_01AC == 260.0f) scene->field_01AC = 0;
}

int lc_round_mode(void)
{
    int mode = battle_get_session_flags();
    return mode ? mode : lc_custom_battle_active();
}

u32 lc_menu_iterator(u32 cursor)
{
    u32 next = battle_command_next_offset(cursor);
    BattleCommandStream *stream = g_battle_command_stream;
    u32 cap;
    if (next != cursor) return next;
    if (!stream || stream->length <= 0) return (u32)-1;
#ifdef LC_ZERO_SMC_HIGH_ATTACK
    cap = ((u32)stream >= 0x80400000U) ? 0xEF9CU : (u32)sizeof(stream->commands);
#else
    cap = (u32)sizeof(stream->commands);
#endif
    while (++next < (u32)stream->length && next < cap) {
        u8 command = stream->commands[next];
        if (command != 0 && command != 255) return next;
    }
    return (u32)-1;
}
