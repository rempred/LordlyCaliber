#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

typedef struct BattleSceneNode {
    int (*callback)(void *);
    int coord_x;
    int coord_y;
    int coord_z;
} BattleSceneNode;

typedef struct BattleSceneContext {
    u8 prefix[0x1C4];
    BattleRosterRecord roster[20];
    u8 field_1524[0x3C00];
    BattleSceneNode root_node;
    u8 field_5134[0xF50];
    u8 field_6084;
} BattleSceneContext;

/* Direct-address resident views (preserve zero symbol relocations). */
#define BATTLE_CLASH_DESCRIPTOR ((BattleClashDescriptor *)0x801976D8U)
#define BATTLE_SESSION_FLAGS (*(u16 *)0x80197B60U)
#define FORMATION_REMAP_TABLE_0 ((const u8 *)0x801CFC98U)
#define FORMATION_REMAP_TABLE_1 ((const u8 *)0x801CFCA4U)
#define FORMATION_REMAP_TABLE_2 ((const u8 *)0x801CFCB0U)
#define SIDE1_REMAP_BANDS ((const double *)0x801D05E0U)
#define SIDE0_REMAP_BANDS ((const double *)0x801D0610U)

extern BattleSceneContext *g_battle_scene_context;

extern int func_0020D9C4(void *);
extern void func_00023780(void *destination, u32 size);
extern void func_001F0F6C(void *node);
extern void func_001F102C(void *node);
extern void func_001F114C(void *actor);
extern u8 class_get_leadership(int primary_class, int secondary_class);
extern int func_002015C8(int primary_class, int secondary_class, int flag10, int flag8);
extern void func_00207658(int *sources, int *contexts, int *flag8s, int *flag10s, int *variants, u32 count);
extern void func_002073CC(int kind, int param);
extern u8 func_0020D434(int formation_row);
extern void func_0020FC7C(BattleRosterRecord *actor);
extern int func_0021062C(int primary_class, int secondary_class, int mode);
extern void func_0021088C(void);
extern void func_00210930(void);

static inline void init_actor_from_player_character(BattleRosterRecord *actor,
                                                    CharacterRecord56 *character,
                                                    u32 member_index)
{
    CharacterRecord56 *source = character;
    u8 copied_alignment;
    int secondary_class_id;
    int is_secondary_class_one;

    func_00023780(actor, sizeof(*actor));
    actor->primary_class_id.word = source->record.primary_class_id;
    secondary_class_id = source->record.secondary_class_id;
    actor->member_index = member_index;
    actor->secondary_class_id.word = secondary_class_id;
    actor->level = source->record.level;
    actor->element = source->record.element;
    actor->max_hp = source->record.max_hp;
    actor->hp = source->record.hp;
    actor->strength = source->record.strength;
    actor->vitality = source->record.vitality;
    actor->intelligence = source->record.intelligence;
    actor->mentality = source->record.mentality;
    actor->agility = source->record.agility;
    actor->dexterity = source->record.dexterity;
    actor->luck = source->record.luck;
    copied_alignment = source->record.alignment;
    actor->reference_alignment = copied_alignment;
    actor->alignment = copied_alignment;
    actor->equipment_slot_0 = source->record.equipment_slot_0;
    actor->equipment_slot_1 = source->record.equipment_slot_1;
    actor->equipment_slot_2 = source->record.equipment_slot_2;
    actor->equipment_slot_3 = source->record.equipment_slot_3;
    actor->fatigue = source->record.fatigue;
    if (!actor) {
        is_secondary_class_one = 0;
    } else {
        is_secondary_class_one = actor->secondary_class_id.word == 1;
    }
    if (is_secondary_class_one) {
        actor->fatigue = 0;
    }
    if (source->record.status_flags & 2) {
        actor->battle_flags |= 0x200;
    }
    if (source->record.status_flags & 4) {
        actor->battle_flags |= 2;
    }
    actor->experience = source->experience;
}

/* Each search observes presence, side, and enable in their original order. */
static inline BattleRosterRecord *find_peer_leader(int inverse_side)
{
    u8 *base = (u8 *)g_battle_scene_context;
    u8 *scan = base;
    u32 search = 0;
    int search_offset = 0;

    do {
        BattleRosterRecord *peer = 0;
        int side;
        int enabled;

        if (search < 20) {
            int present = ((BattleRosterRecord *)(scan + 0x1C4))->primary_class_id.word;
            if (present) {
                int actor_offset = search_offset + 0x1C4;
                peer = (BattleRosterRecord *)(base + actor_offset);
            }
        }
        if (!peer) {
            side = 0;
        } else {
            side = ((peer->battle_flags >> 8) ^ inverse_side) & 1;
        }
        if (side) {
            if (!peer) {
                enabled = 0;
            } else {
                enabled = (peer->battle_flags >> 9) & 1;
            }
            if (enabled) {
                return peer;
            }
        }
        scan += sizeof(BattleRosterRecord);
        search++;
        search_offset += sizeof(BattleRosterRecord);
    } while ((int)search < 20);

    return 0;
}

static inline void apply_peer_attack_bonus(BattleRosterRecord *actor, int inverse_side)
{
    BattleRosterRecord *peer = find_peer_leader(inverse_side);

    if (!peer) {
        return;
    }
    if (actor == peer) {
        return;
    }
    if (peer->secondary_class_id.word != 0x21) {
        return;
    }
    if (peer->battle_flags & 1) {
        return;
    }
    if ((peer->battle_flags >> 1) & 1) {
        return;
    }

    actor->action_limit =
        (u8)class_get_row_attack_count(actor->primary_class_id.bytes.low,
                                       actor->secondary_class_id.bytes.low,
                                       func_0020D434(actor->formation_row) & 0xFF) + 1;
}

/* Queue submission consumes the pointer slots, not their target objects. */
static inline void submit_actor_child_slot(BattleRosterRecord *actor, int slot_index)
{
    if (actor->primary_children[slot_index]) {
        func_001F0F6C(actor->primary_children[slot_index]);
    }
    if (actor->secondary_children[slot_index]) {
        func_001F102C(actor->secondary_children[slot_index]);
    }
}

static inline BattleRosterRecord *scene_actor(u32 index, int offset)
{
    u8 *scene;

    if (index >= 20) {
        return 0;
    }
    scene = (u8 *)g_battle_scene_context;
    if (!((BattleRosterRecord *)(scene + offset + 0x1C4))->primary_class_id.word) {
        return 0;
    }
    return (BattleRosterRecord *)(scene + (offset + 0x1C4));
}

/* Keep the ordinal conversion: it retains GCC's unused predicate slot while
 * the zero-based caller counter shares its register with the later scans. */
static inline BattleRosterRecord *scene_actor_ordinal(u32 visit, int offset)
{
    u8 *scene;

    visit--;
    if (visit >= 20) {
        return 0;
    }
    scene = (u8 *)g_battle_scene_context;
    if (!((BattleRosterRecord *)(scene + offset + 0x1C4))->primary_class_id.word) {
        return 0;
    }
    return (BattleRosterRecord *)(scene + (offset + 0x1C4));
}

/* Adjacent half-open bands reuse the boundary already loaded on that path. */
static inline u8 remap_formation_token(float position, u8 input, const double *bands)
{
    double boundary = bands[0];

    if (position >= boundary) {
        boundary = bands[1];
        if (position < boundary) {
            return FORMATION_REMAP_TABLE_0[input];
        }
    } else {
        boundary = bands[2];
    }

    if (position >= boundary) {
        boundary = bands[3];
        if (position < boundary) {
            return FORMATION_REMAP_TABLE_1[input];
        }
    } else {
        boundary = bands[4];
    }

    if (position >= boundary && position < bands[5]) {
        return FORMATION_REMAP_TABLE_2[input];
    }

    return input;
}

static inline u8 token_column(u8 token)
{
    return (u32)token % 3;
}

static inline u8 token_row(u8 token)
{
    return (u32)token / 3;
}

static inline int actor_has_flag_9_inline(BattleRosterRecord *actor)
{
    if (!actor) {
        return 0;
    }
    return (actor->battle_flags >> 9) & 1;
}

void battle_roster_build_scene_actors(int selector)
{
    int sources[18];
    int contexts[18];
    u32 resources[18];
    int variants[18];
    int flag10s[18];
    int flag8s[18];
    int leadership_latch;
    int actor_count;
    int slot;
    int index;
    BattleRosterRecord *actor;
    SquadRecord *squad;
    CharacterRecord *member_record;
    BattleSoldierPool *soldier_pool;
    /* The member index, resource count and final roster counter reuse one word.
     * Keep the separate byte load for the character initializer argument. */
    u32 member_index_or_count;
    u8 token;
    u32 actor_or_resource_index;

    g_battle_scene_context->root_node.callback = func_0020D9C4;
    g_battle_scene_context->root_node.coord_x = -0x11D0;
    g_battle_scene_context->root_node.coord_y = -0x11D0;
    g_battle_scene_context->root_node.coord_z = -0x11D0;
    func_001F0F6C(&g_battle_scene_context->root_node);
    actor_count = 0;
    leadership_latch = 0;

    if (BATTLE_CLASH_DESCRIPTOR->terrain) {
        for (slot = 0; slot < 5; slot++) {
            u8 squad_index = BATTLE_CLASH_DESCRIPTOR->side1.squad_index;
            u8 member_index;
            u8 member_index_arg;

            squad = &g_squad_records[squad_index];
            member_index = squad->members[slot];
            if (member_index) {
                float position;

                actor = &g_battle_scene_context->roster[actor_count];
                if (squad_index < 30) {
                    member_record = &g_player_character_records[member_index].record;
                    soldier_pool = &g_player_soldier_pool;
                } else {
                    member_record = &g_scenario_character_records[member_index];
                    soldier_pool = &g_scenario_soldier_pool;
                }

                position = BATTLE_CLASH_DESCRIPTOR->side1.angle;
                token = remap_formation_token(position, squad->positions[slot], SIDE1_REMAP_BANDS);
                member_index_arg = squad->members[slot];
                member_index_or_count = member_index_arg;
                if (member_index_or_count < 100) {
                    if ((member_record->hp != 0) | (selector != 0)) {
                        if (BATTLE_CLASH_DESCRIPTOR->side1.squad_index < 30) {
                            init_actor_from_player_character(
                                actor, &g_player_character_records[member_index_or_count], member_index_or_count);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, member_index_arg);
                        }
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            func_00023780(actor, sizeof(*actor));
                            continue;
                        }
                        if (actor->primary_class_id.word == 0x87 ||
                            actor->primary_class_id.word == 0x88 ||
                            actor->primary_class_id.word == 0xA1) {
                            token = squad->positions[slot];
                        }
                        actor->battle_flags |= 0x500;
                        actor->formation_column = token_column(token);
                        actor->formation_row = token_row(token);
                        func_0020CBDC(actor, 0);
                        apply_peer_attack_bonus(actor, 0);
                        if (actor->primary_class_id.word == 0x87) {
                            for (index = 0; index < 3; index++) {
                                submit_actor_child_slot(actor, index);
                            }
                            actor_count++;
                            actor = &g_battle_scene_context->roster[actor_count];
                            battle_roster_init_actor_from_scenario_member(actor, squad->members[slot]);
                            actor->formation_column = token_column(token);
                            actor->formation_row = token_row(token);
                            func_0020CBDC(actor, 1);
                            actor->action_limit = 0;
                            actor->actions_used = 0;
                        }
                        if (actor_has_flag_9_inline(actor) &&
                            (class_get_leadership(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low) & 0xFF) == 2) {
                            leadership_latch = 1;
                        }
                    }
                } else {
                    if (soldier_pool->hp[member_index_or_count - 100]) {
                        if (BATTLE_CLASH_DESCRIPTOR->side1.squad_index < 30) {
                            init_actor_from_player_character(actor, &g_player_character_records[0], 0);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, 0);
                        }
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            func_00023780(actor, sizeof(*actor));
                            continue;
                        }
                        actor->battle_flags |= 0x500;
                        actor->formation_column = token_column(token);
                        actor->formation_row = token_row(token);
                        actor->member_index = squad->members[slot];
                        actor->hp = soldier_pool->hp[actor->member_index - 100];
                        actor->max_hp = soldier_pool->max_hp;
                        if (soldier_pool->status_flags[actor->member_index - 100] & 4) {
                            actor->battle_flags |= 2;
                        }
                        func_0020CBDC(actor, leadership_latch);
                        apply_peer_attack_bonus(actor, 0);
                    }
                }
                for (index = 0; index < 3; index++) {
                    submit_actor_child_slot(actor, index);
                }
                actor_count++;
            }
        }
    }

    {
        int roster_index = actor_count;
        leadership_latch = 0;

        for (slot = 0; slot < 5; slot++) {
            u8 squad_index = BATTLE_CLASH_DESCRIPTOR->side0.squad_index;
            u8 member_index;
            u8 member_index_arg;

            squad = &g_squad_records[squad_index];
            member_index = squad->members[slot];
            if (member_index) {
                float position;

                if (BATTLE_SESSION_FLAGS & 0x8000) {
                    if (slot != 0) {
                        continue;
                    }
                }
                actor = &g_battle_scene_context->roster[roster_index];
                if (squad_index < 30) {
                    member_record = &g_player_character_records[member_index].record;
                    soldier_pool = &g_player_soldier_pool;
                } else {
                    member_record = &g_scenario_character_records[member_index];
                    soldier_pool = &g_scenario_soldier_pool;
                }

                position = BATTLE_CLASH_DESCRIPTOR->side0.angle;
                token = remap_formation_token(position, squad->positions[slot], SIDE0_REMAP_BANDS);
                member_index_arg = squad->members[slot];
                member_index_or_count = member_index_arg;
                if (member_index_or_count < 100) {
                    if ((member_record->hp != 0) | (selector != 0)) {
                        if (BATTLE_CLASH_DESCRIPTOR->side0.squad_index < 30) {
                            init_actor_from_player_character(
                                actor, &g_player_character_records[member_index_or_count], member_index_or_count);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, member_index_arg);
                        }
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            func_00023780(actor, sizeof(*actor));
                            continue;
                        }
                        actor->battle_flags &= ~0x500;
                        actor->formation_column = 2 - token_column(token);
                        actor->formation_row = 8 - token_row(token);
                        func_0020CBDC(actor, 0);
                        apply_peer_attack_bonus(actor, 1);
                        if (actor_has_flag_9_inline(actor) &&
                            (class_get_leadership(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low) & 0xFF) == 2) {
                            leadership_latch = 1;
                        }
                    }
                } else {
                    if (soldier_pool->hp[member_index_or_count - 100]) {
                        if (BATTLE_CLASH_DESCRIPTOR->side0.squad_index < 30) {
                            init_actor_from_player_character(actor, &g_player_character_records[0], 0);
                        } else {
                            battle_roster_init_actor_from_scenario_member(actor, 0);
                        }
                        if (!g_battle_scene_context->field_6084 && (actor->battle_flags & 2)) {
                            func_00023780(actor, sizeof(*actor));
                            continue;
                        }
                        actor->battle_flags &= ~0x500;
                        actor->formation_column = 2 - token_column(token);
                        actor->formation_row = 8 - token_row(token);
                        actor->member_index = squad->members[slot];
                        actor->hp = soldier_pool->hp[actor->member_index - 100];
                        actor->max_hp = soldier_pool->max_hp;
                        if (soldier_pool->status_flags[actor->member_index - 100] & 4) {
                            actor->battle_flags |= 2;
                        }
                        func_0020CBDC(actor, leadership_latch);
                        apply_peer_attack_bonus(actor, 1);
                    }
                }
                for (index = 0; index < 3; index++) {
                    submit_actor_child_slot(actor, index);
                }
                roster_index++;
            }
        }
    }

    member_index_or_count = 0;
    {
        int sort_offset = 0;

        for (actor_or_resource_index = 0; actor_or_resource_index < 20;
             actor_or_resource_index++, sort_offset += sizeof(BattleRosterRecord)) {
            actor = scene_actor_ordinal(actor_or_resource_index + 1U, sort_offset);
            if (actor) {
                u32 key;
                u32 shift;
                int context;
                int variant;
                int flag10;
                int flag8;

                variant = equipment_find_weapon(actor->equipment_slot_0, actor->equipment_slot_1,
                                                actor->equipment_slot_2, actor->equipment_slot_3) & 0xFFFF;
                flag8 = (actor->battle_flags >> 8) & 1;
                flag10 = (actor->battle_flags >> 10) & 1;
                for (index = 0; index < member_index_or_count; index++) {
                    if (actor->primary_class_id.word == sources[index] && variant == variants[index] &&
                        flag10 == flag10s[index] && flag8 == flag8s[index]) {
                        break;
                    }
                }
                if (index < member_index_or_count) {
                    continue;
                }

                key = func_002015C8(actor->primary_class_id.word, actor->secondary_class_id.word, flag10, flag8);
                for (index = 0; index < member_index_or_count; index++) {
                    if (key < resources[index]) {
                        break;
                    }
                }
                for (shift = member_index_or_count; index < shift; shift--) {
                    sources[shift] = sources[shift - 1];
                    contexts[shift] = contexts[shift - 1];
                    resources[shift] = resources[shift - 1];
                    variants[shift] = variants[shift - 1];
                    flag10s[shift] = flag10s[shift - 1];
                    flag8s[shift] = flag8s[shift - 1];
                }
                sources[shift] = actor->primary_class_id.word;
                context = actor->secondary_class_id.word;
                member_index_or_count++;
                resources[shift] = key;
                variants[shift] = variant;
                flag10s[shift] = flag10;
                flag8s[shift] = flag8;
                contexts[shift] = context;
            }
        }
    }

    if (member_index_or_count) {
        actor_or_resource_index = 0;
        while (actor_or_resource_index < member_index_or_count) {
            u32 run = 1;

            /* Retail compares run with the total count even after actorIndex advances. */
            while (run < member_index_or_count &&
                   resources[actor_or_resource_index + run] == resources[actor_or_resource_index]) {
                run++;
            }
            func_00207658(sources + actor_or_resource_index, contexts + actor_or_resource_index,
                          flag8s + actor_or_resource_index, flag10s + actor_or_resource_index,
                          variants + actor_or_resource_index, run);
            actor_or_resource_index += run;
        }

        func_002073CC(5, 0);
        func_0021088C();

        {
            int policy_offset;
            BattleRosterRecord *policy_actor;

            member_index_or_count = 0;
            policy_offset = 0;
            do {
                policy_actor = scene_actor(member_index_or_count, policy_offset);
                if (policy_actor && !((policy_actor->battle_flags >> 1) & 1) &&
                    !func_0021062C(policy_actor->primary_class_id.word, policy_actor->secondary_class_id.word, 4)) {
                    int side = battle_actor_is_side_zero(policy_actor);
                    BattleSideSource *side_setup = &g_battle_side1_source;

                    if (side) {
                        side_setup--;
                    }
                    if (side_setup->flags & 2) {
                        policy_actor->battle_flags |= 4;
                        func_0020FC7C(policy_actor);
                    }
                }
                member_index_or_count++;
                policy_offset += sizeof(BattleRosterRecord);
            } while ((int)member_index_or_count < 20);
        }

        func_00210930();

        {
            int update_offset;
            BattleRosterRecord *update_actor;

            actor_or_resource_index = 0;
            update_offset = 0;
            do {
                update_actor = scene_actor(actor_or_resource_index, update_offset);
                if (update_actor) {
                    index = 0;
                    do {
                        func_001F114C(update_actor);
                        index++;
                    } while (index < 10);
                }
                actor_or_resource_index++;
                update_offset += sizeof(BattleRosterRecord);
            } while ((int)actor_or_resource_index < 20);
        }
    }
}
