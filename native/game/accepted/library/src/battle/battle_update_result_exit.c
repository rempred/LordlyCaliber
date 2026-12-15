/*
 * Move paired children across the scene in result phase 4. The side outcome
 * selects the direction, and a full fade or an offscreen check ends the phase.
 */
#include "common/types.h"
#include "game/battle_predicates.h"
#include "game/battle_scene.h"
#include "game/combat_selector.h"
#include "game/battle_record_flag.h"

typedef float f32;

f32 func_001FF7EC(s16, s16);
f32 battle_art_get_movement_speed_1(s32, s32);
void battle_dispatch_state_selector(s32 selector);
void *battle_roster_lookup_actor(unsigned int index);
void func_0021824C(s32 *, s32 *, s32 *, s32 *);

extern u8 D_801CEAAB;

typedef struct {
    BattleSceneNode node;
    u8 unknown10[0xC];
    u16 x;
    u16 y;
    s16 z;
    u8 unknown22[0x22];
    Func001F0E64Record animation;
} ResultChild;

void func_00218B58(void)
{
    s32 side0_outcome;
    s32 side1_outcome;
    s32 fade_active;
    s32 secondary_flag;
    s32 frame;
    s32 index;
    BattleRosterRecord *actor;

    func_0021824C(&side0_outcome, &side1_outcome, &fade_active, &secondary_flag);
    frame = g_battle_scene_context->phase_timer;
    if (frame == 0) {
        s32 actor_index;

        for (actor_index = 0; actor_index < 20; ++actor_index) {
            void **slot;
            void **end;

            actor = battle_roster_lookup_actor(actor_index);
            if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_has_flag_1(actor)) {
                continue;
            }
            if (actor->hp ||
                (g_battle_scene_context->forced_result_mode == 1 && battle_actor_is_side_zero(actor))) {
                slot = actor->primary_children;
            } else if (g_battle_scene_context->forced_result_mode == 2 && battle_actor_is_side_one(actor)) {
                slot = actor->primary_children;
            } else {
                continue;
            }

            end = slot + 3;
            do {
                s32 outcome;
                s32 anim_id;
                Func001F0E64Record *animation;

                if (!*slot) {
                    continue;
                }
                if (battle_actor_is_side_zero(actor) && (u32)(side0_outcome - 1) < 2U) {
                    outcome = side0_outcome;
                } else if (battle_actor_is_side_one(actor) && (u32)(side1_outcome - 1) < 2U) {
                    outcome = side1_outcome;
                } else {
                    continue;
                }

                anim_id = 5;
                animation = &((ResultChild *)*slot)->animation;
                if (outcome == 1) {
                    anim_id = 0xB;
                }
                func_001F0E64(animation, anim_id);
            } while (++slot < end);
        }
    } else {
        if (fade_active) {
            if (D_801CEAAB == 0xFF) {
                battle_dispatch_state_selector(0xA);
                return;
            }
            index = frame - 16;
            frame = index * 4;
            if (frame < 0) {
                frame = 0;
            }
            if (frame >= 0x100) {
                frame = 0xFF;
            }
            D_801CEAAB = frame;
        } else {
            s32 all_offscreen = 1;

            if (!side0_outcome && !side1_outcome) {
                battle_dispatch_state_selector(0xA);
                return;
            }
            for (index = 0; index < 20; ++index) {
                BattleRosterRecord *checked_actor;
                ResultChild *child;

                checked_actor = battle_roster_lookup_actor(index);
                if (battle_actor_is_absent_or_has_flag_0(checked_actor) ||
                    battle_actor_has_flag_1(checked_actor)) {
                    continue;
                }
                if (!checked_actor->hp &&
                    !(g_battle_scene_context->forced_result_mode == 1 && battle_actor_is_side_zero(checked_actor)) &&
                    !(g_battle_scene_context->forced_result_mode == 2 && battle_actor_is_side_one(checked_actor))) {
                    continue;
                }
                if (battle_actor_is_side_zero(checked_actor) && ((side0_outcome == 0) | (side0_outcome == 3))) {
                    continue;
                }
                if (battle_actor_is_side_one(checked_actor) && ((side1_outcome == 0) | (side1_outcome == 3))) {
                    continue;
                }
                child = checked_actor->primary_children[0];
                all_offscreen &= -((u16)(child->x + 0x18F) >= 0x2BBU);
            }
            if (all_offscreen) {
                battle_dispatch_state_selector(0xA);
                return;
            }
        }

        if (side0_outcome || side1_outcome) {
            for (index = 0; index < 20; ++index) {
                s32 step;
                u32 i;

                actor = battle_roster_lookup_actor(index);
                if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_has_flag_1(actor) ||
                    battle_actor_has_flag_12(actor)) {
                    continue;
                }
                if (!actor->hp &&
                    !(g_battle_scene_context->forced_result_mode == 1 && battle_actor_is_side_zero(actor)) &&
                    !(g_battle_scene_context->forced_result_mode == 2 && battle_actor_is_side_one(actor))) {
                    continue;
                }

                step = (s32)(battle_art_get_movement_speed_1(actor->primary_class_id.word,
                                                            actor->secondary_class_id.word) / 2.0f);
                for (i = 0; i < 3; ++i) {
                    ResultChild *child;

                    if (!actor->primary_children[i]) {
                        continue;
                    }
                    if (battle_actor_is_side_zero(actor)) {
                        if (side0_outcome == 1) {
                            ((ResultChild *)actor->primary_children[i])->x += step;
                        }
                        if (side0_outcome == 2) {
                            ((ResultChild *)actor->primary_children[i])->x -= step;
                        }
                    } else {
                        if (side1_outcome == 1) {
                            ((ResultChild *)actor->primary_children[i])->x -= step;
                        }
                        if (side1_outcome == 2) {
                            ((ResultChild *)actor->primary_children[i])->x += step;
                        }
                        if (fade_active && !secondary_flag && side1_outcome) {
                            s32 fade = actor->unknown98[0xAB - 0x98] - 4;

                            if (fade < 0) {
                                fade = 0;
                            }
                            actor->unknown98[0xAC - 0x98] = fade;
                            actor->unknown98[0xAB - 0x98] = fade;
                        }
                    }

                    child = actor->primary_children[i];
                    ((ResultChild *)actor->primary_children[i])->y =
                        (s32)func_001FF7EC((s16)child->x, child->z);
                    ((ResultChild *)actor->secondary_children[i])->x =
                        ((ResultChild *)actor->primary_children[i])->x;
                    ((ResultChild *)actor->secondary_children[i])->y =
                        ((ResultChild *)actor->primary_children[i])->y;
                    ((ResultChild *)actor->primary_children[i])->node.coord_x =
                        (s16)((ResultChild *)actor->primary_children[i])->x * 30;
                }
            }
        }
    }
    ++g_battle_scene_context->phase_timer;
}
