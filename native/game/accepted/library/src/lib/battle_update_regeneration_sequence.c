#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "game/character_record.h"
#include "game/combat_selector.h"

typedef struct {
    u8 pad_00[0x34];
    s16 fade_level;
    u8 pad_36[0xE];
    Func001F0E64Record pose;
} RegenerationChild;

typedef struct {
    s32 ticks;
    BattleRosterRecord *actor;
    s32 empty_sides;
} RegenerationState;

extern s32 D_801CE8FC;
void *battle_roster_lookup_actor(unsigned int actor_index);
extern void battle_dispatch_state_selector(int);
extern void battle_actor_prepare_class_poses(u8 *, int);
extern void battle_scene_append_primary_node(void *);
extern void battle_scene_append_secondary_node(void *);
extern void battle_show_message(s8 *, int);
extern int sprintf(char *, const char *, ...);
extern int battle_is_special_encounter(void);
extern void battle_roster_stage_regenerating_members(void);
extern int battle_roster_check_regeneration_conflicts(u8 *);
extern int func_002015C8(int, int, int, int);
extern void battle_actor_create_child_pair(u8 *, int, int, int, int);
extern const char D_801E675C[];

#define SCENE_PHASE (g_battle_scene_context->phase_timer)
#define SCENE_SLOT (g_battle_scene_context->slot_6050.phase_ticks)
#define REGENERATION ((RegenerationState *)&g_battle_scene_context->promoted_replacement)
#define SLOT_MARK(record) (*(s32 *)((record)->target_actor_index_bytes))

static inline RegenerationChild *primary_child(BattleRosterRecord *actor)
{
    return actor->primary_children[0];
}

static inline RegenerationChild *secondary_child(BattleRosterRecord *actor)
{
    return actor->secondary_children[0];
}

void battle_update_regeneration_sequence(void)
{
    char message[128];
    BattleRosterRecord *actor;
    int index, side_one_count, side_zero_count, empty_sides;

    switch (SCENE_PHASE) {
    case 0: {
        BattleRosterRecord *lead;
        if (battle_is_special_encounter() &&
            (!(lead = battle_roster_find_first_side_one_with_flag_9()) ||
             !lead->hp || battle_actor_has_flag_1(lead))) {
            battle_dispatch_state_selector(3);
            break;
        }
        empty_sides = 0;
        side_zero_count = side_one_count = 0;
        SCENE_SLOT = 0;
        SCENE_PHASE = 1;
        for (index = 0; index < 20; index++) {
            BattleRosterRecord *entry = battle_roster_lookup_actor(index);
            if (!battle_actor_is_absent_or_has_flag_0(entry) && !battle_actor_has_flag_12(entry) &&
                !battle_actor_has_flag_1(entry)) {
                if (battle_actor_is_side_zero(entry)) side_zero_count++;
                else side_one_count++;
            }
        }
        if (!side_zero_count) empty_sides |= 1;
        if (!side_one_count) empty_sides |= 2;
        REGENERATION->empty_sides = empty_sides;
        battle_roster_stage_regenerating_members();
        {
            int slot;
            for (slot = 0; slot < 20; slot++) {
                BattleRosterRecord *entry = battle_roster_lookup_actor(slot);
                if (entry) SLOT_MARK(entry) = 0;
            }
        }
        break;
    }
    case 1:
        if (SCENE_SLOT < 20) {
            do {
                const u8 *name;
                actor = battle_roster_lookup_actor(SCENE_SLOT);
                if (actor && battle_actor_is_absent_or_has_flag_0(actor) &&
                    battle_actor_secondary_class_is_45_to_48(actor) && !battle_actor_has_flag_1(actor) &&
                    !SLOT_MARK(actor) &&
                    (!(REGENERATION->empty_sides & 1) || !battle_actor_is_side_zero(actor)) &&
                    (!(REGENERATION->empty_sides & 2) || !battle_actor_is_side_one(actor)) &&
                    !battle_roster_check_regeneration_conflicts((u8 *)actor)) {
                    if (battle_actor_is_side_zero(actor)) {
                        name = g_player_character_records[actor->member_index].record.name;
                    } else {
                        name = g_scenario_character_records[actor->member_index].name;
                    }
                    sprintf(message, &D_801E675C[0x1C], name);
                    battle_show_message((s8 *)message, battle_actor_is_side_zero(actor));
                    SLOT_MARK(actor) = 1;
                    actor->body_resource_key = func_002015C8(
                        actor->primary_class_id.word, actor->secondary_class_id.word,
                        battle_actor_is_side_one(actor), battle_actor_is_side_one(actor));
                    battle_actor_create_child_pair((u8 *)actor, 0, 0, 0, 0);
                    battle_actor_prepare_class_poses((u8 *)actor, actor->secondary_class_id.word);
                    func_001F0E64(&primary_child(actor)->pose, 0);
                    primary_child(actor)->fade_level = secondary_child(actor)->fade_level = 0;
                    actor->battle_flags &= ~1u;
                    battle_scene_append_primary_node(actor->primary_children[0]);
                    battle_scene_append_secondary_node(actor->secondary_children[0]);
                    REGENERATION->ticks = 0;
                    SCENE_PHASE = 2;
                    REGENERATION->actor = actor;
                    break;
                }
                /* This view keeps KMC from reusing the scene pointer in the loop test. */
                {
                    struct SceneSlot { BattleSceneContext *scene; };
                    BattleSceneContext *scene = ((struct SceneSlot *)&g_battle_scene_context)->scene;
                    s32 *slot = &scene->slot_6050.phase_ticks;

                    *slot = scene->slot_6050.phase_ticks + 1;
                }
            } while (SCENE_SLOT < 20);
        }
        if (SCENE_SLOT >= 20) {
            battle_dispatch_state_selector(3);
        }
        break;
    case 2:
        if (REGENERATION->ticks >= 10) {
            if (REGENERATION->ticks < 50) {
                BattleRosterRecord *fading = REGENERATION->actor;
                int level = primary_child(fading)->fade_level + 8;
                u32 secondary_level;
                int hp;
                u32 maximum;

                if (level > 255) level = 255;
                maximum = D_801CE8FC;
                primary_child(fading)->fade_level = level;
                secondary_level = secondary_child(fading)->fade_level + maximum / 30;
                if (secondary_level > maximum) secondary_level = maximum;
                secondary_child(fading)->fade_level = secondary_level;
                hp = fading->hp + (u16)((u32)fading->max_hp / 30);
                if (hp > fading->max_hp) hp = fading->max_hp;
                fading->hp = hp;
            } else {
                BattleRosterRecord *fading = REGENERATION->actor;
                primary_child(fading)->fade_level = 255;
                secondary_child(fading)->fade_level = D_801CE8FC;
                fading->hp = fading->max_hp;
                SCENE_PHASE = 1;
                SCENE_SLOT++;
            }
        }
        REGENERATION->ticks++;
    }
}
