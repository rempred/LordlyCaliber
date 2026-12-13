#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/character_record.h"
#include "game/combat_selector.h"

extern s32 D_801CE8FC;
#define SCENE_PHASE (g_battle_scene_context->phase_timer)
#define SCENE_SLOT (g_battle_scene_context->slot_6050.phase_ticks)
#define SCENE_TICKS (*(s32 *)&g_battle_scene_context->promoted_replacement)
#define SCENE_ACTOR (*(BattleRosterRecord **)&g_battle_scene_context->field_6058[0])
#define SCENE_EMPTY_SIDES (*(s32 *)&g_battle_scene_context->field_6058[4])
#define CHILD_FIELD(child,type,offset) (*(type *)((u8 *)(child) + (offset)))
#define LEVEL(child) CHILD_FIELD(child, s16, 0x34)
extern void *battle_roster_lookup_actor(unsigned index);
extern void battle_dispatch_state_selector(int);
extern void battle_actor_prepare_class_poses(u8 *, int);
extern void battle_scene_append_primary_node(void *);
extern void battle_scene_append_secondary_node(void *);
extern void battle_show_message(s8 *, int);
extern int sprintf(char *, const char *, ...);
#define SLOT_MARK(record) (*(s32 *)((record)->target_actor_index_bytes))
extern int battle_is_special_encounter(void);
extern void battle_roster_stage_regenerating_members(void);
extern int battle_roster_check_regeneration_conflicts(u8 *);
extern int func_002015C8(int, int, int, int);
extern void battle_actor_create_child_pair(u8 *, int, int, int, int);
extern char D_801E675C[];
#define REGENERATION_FORMAT (D_801E675C + 0x1C)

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
        SCENE_EMPTY_SIDES = empty_sides;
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
                    (!(SCENE_EMPTY_SIDES & 1) || !battle_actor_is_side_zero(actor)) &&
                    (!(SCENE_EMPTY_SIDES & 2) || !battle_actor_is_side_one(actor)) &&
                    !battle_roster_check_regeneration_conflicts((u8 *)actor)) {
                    if (battle_actor_is_side_zero(actor)) name = g_player_character_records[actor->member_index].record.name;
                    else name = g_scenario_character_records[actor->member_index].name;
                    sprintf(message, REGENERATION_FORMAT, name);
                    battle_show_message((s8 *)message, battle_actor_is_side_zero(actor));
                    SLOT_MARK(actor) = 1;
                    actor->body_resource_key = func_002015C8(actor->primary_class_id.word, actor->secondary_class_id.word,
                                                              battle_actor_is_side_one(actor), battle_actor_is_side_one(actor));
                    battle_actor_create_child_pair((u8 *)actor, 0, 0, 0, 0);
                    battle_actor_prepare_class_poses((u8 *)actor, actor->secondary_class_id.word);
                    func_001F0E64((Func001F0E64Record *)((u8 *)actor->primary_children[0] + 0x44), 0);
                    LEVEL(actor->primary_children[0]) = LEVEL(actor->secondary_children[0]) = 0;
                    actor->battle_flags &= ~1u;
                    battle_scene_append_primary_node(actor->primary_children[0]);
                    battle_scene_append_secondary_node(actor->secondary_children[0]);
                    SCENE_TICKS = 0;
                    SCENE_PHASE = 2;
                    SCENE_ACTOR = actor;
                    break;
                }
                /* The loop rereads the scene pointer after publishing the slot. */
                *(s32 *)((u8 *)g_battle_scene_context + 0x6050) = SCENE_SLOT + 1;
            } while ((*(BattleSceneContext **)0x801CE8BC)->slot_6050.phase_ticks < 20);
        }
        if (SCENE_SLOT >= 20) {
            battle_dispatch_state_selector(3);
        }
        break;
    case 2:
        if (SCENE_TICKS >= 10) {
            if (SCENE_TICKS < 50) {
                BattleRosterRecord *fading = SCENE_ACTOR;
                int level = LEVEL(fading->primary_children[0]) + 8;
                u32 secondary;
                int hp;
                u32 maximum;
                if (level > 255) level = 255;
                maximum = D_801CE8FC;
                LEVEL(fading->primary_children[0]) = level;
                secondary = LEVEL(fading->secondary_children[0]) + maximum / 30;
                if (secondary > maximum) secondary = maximum;
                LEVEL(fading->secondary_children[0]) = secondary;
                hp = fading->hp + (u16)((u32)fading->max_hp / 30);
                if (hp > fading->max_hp) hp = fading->max_hp;
                fading->hp = hp;
            } else {
                BattleRosterRecord *fading = SCENE_ACTOR;
                LEVEL(fading->primary_children[0]) = 255;
                LEVEL(fading->secondary_children[0]) = D_801CE8FC;
                fading->hp = fading->max_hp;
                SCENE_PHASE = 1;
                SCENE_SLOT++;
            }
        }
        SCENE_TICKS++;
    }
}
