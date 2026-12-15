/*
 * Run the battle overlay frame callback in D_801E5AA0.
 * Dispatch by result_phase, update actors and effects,
 * and write back the final roster and result code.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "game/battle_effect_updates.h"
#include "game/battle_record_flag.h"
#include "game/battle_recruitment.h"

void inventory_recount_equipped(void);
void func_0005a0f4(void);
void battle_scene_tick_resource_caches(void);
void func_001FFE80(void);
void func_002071F4(void);
void func_00208D80(void);
void func_00208DC8(void *channel, s32 request);
void func_00208EB0(void);
void battle_dispatch_state_selector(s32 selector);
s32 battle_get_clash_flag_40(void);
s32 battle_get_clash_flag_08(void);
void *battle_roster_lookup_actor(unsigned int index);
void func_00215CF0(void);
void func_00217BA8(void);
void func_0021840C(void);
void func_00218B58(void);
void battle_update_post_battle_rewards(void);
void battle_update_soldier_promotion_sequence(void);
void func_0021B0A0(void);
void battle_scene_sort_draw_queue(void);
void func_0021B438(void);
void battle_roster_reset_member_fatigue(void);
void battle_roster_write_back_members(void);
void func_002215D0(void);
s32 battle_write_back_and_query_result_flags(void);
void func_0025FCB4(void);

extern u16 D_800E8100;
extern u8 D_800EB1F0[];
extern u8 D_80193670;
extern u8 D_80193671;
extern u8 D_80193672;
extern u8 D_80193673;
extern u8 D_801936E0;
extern u8 D_801CEAA8, D_801CEAA9, D_801CEAAA, D_801CEAAB;

/* Inlining the read keeps KMC from sharing the address with the flag store. */
static __inline__ u8 read_clash_flags(void)
{
    return g_battle_clash_descriptor.flags;
}

s32 func_0021B894(void)
{
    s32 member_slot;
    s32 active_count;
    s32 actor_index;
    u16 outcome_bits;
    u16 result_code;
    s32 phase;
    u32 slot;
    u8 member_index;
    u8 last_secondary_class_id;
    SquadRecord *prior_squad_source;
    BattleRosterRecord *side0_leader;
    BattleRosterRecord *side1_leader;
    void *actor;
    BattleSceneContext *scene_ctx;
    u32 roster_address;
    volatile u8 *flag_ptr;

    scene_ctx = g_battle_scene_context;
    phase = scene_ctx->result_phase;
    result_code = 0;

    switch (phase) {
    case 0:
        func_00208D80();
        func_002071F4();
        battle_scene_tick_resource_caches();
        if ((D_800E8100 & 0x1000) && !battle_get_clash_flag_08() && !D_801936E0) {
            BattleSceneContext *scene = g_battle_scene_context;

            if (scene->result_phase == 1 && scene->field_606E[scene->field_6072] == 0) {
                g_battle_clash_descriptor.flags = read_clash_flags() ^ 0x20;
                func_00208DC8(D_800EB1F0, 0x2D6);
            }
        }
        func_0021B0A0();
        func_002215D0();
        battle_effect_update_all();
        func_0025FCB4();
        func_0021B438();
        battle_scene_sort_draw_queue();
        func_001FFE80();
        func_001F1E18();
        func_0005a0f4();
        func_00208EB0();
        break;

    case 1:
        func_00208D80();
        func_00215CF0();
        func_002071F4();
        battle_scene_tick_resource_caches();
        if ((D_800E8100 & 0x1000) && !battle_get_clash_flag_08() && !D_801936E0) {
            BattleSceneContext *scene = g_battle_scene_context;

            if (scene->result_phase == phase && scene->field_606E[scene->field_6072] == 0) {
                g_battle_clash_descriptor.flags = read_clash_flags() ^ 0x20;
                func_00208DC8(D_800EB1F0, 0x2D6);
            }
        }
        func_0021B0A0();
        func_002215D0();
        battle_effect_update_all();
        func_0025FCB4();
        func_0021B438();
        battle_scene_sort_draw_queue();
        func_001FFE80();
        func_001F1E18();
        func_00208EB0();
        break;

    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 11:
    case 12:
        func_00208D80();
        switch (g_battle_scene_context->result_phase) {
        case 2:
            func_00217BA8();
            break;
        case 3:
            func_0021840C();
            break;
        case 4:
            func_00218B58();
            break;
        case 5:
            battle_update_post_battle_rewards();
            break;
        case 6:
            battle_update_persuasion_sequence();
            break;
        case 7:
            battle_update_class_change_sequence();
            break;
        case 8:
            battle_update_soldier_promotion_sequence();
            break;
        case 11:
            func_0021A5C8();
            break;
        case 12:
            battle_update_regeneration_sequence();
            break;
        }
        func_002071F4();
        battle_scene_tick_resource_caches();
        if (!(g_battle_scene_context->flags_604C & 1)) {
            if ((D_800E8100 & 0x1000) && !battle_get_clash_flag_08() && !D_801936E0) {
                BattleSceneContext *scene = g_battle_scene_context;

                if (scene->result_phase == 1 && scene->field_606E[scene->field_6072] == 0) {
                    g_battle_clash_descriptor.flags = read_clash_flags() ^ 0x20;
                    func_00208DC8(D_800EB1F0, 0x2D6);
                }
            }
            func_0021B0A0();
            func_002215D0();
            battle_effect_update_all();
            func_0025FCB4();
            func_0021B438();
            battle_scene_sort_draw_queue();
            func_001FFE80();
        }
        func_001F1E18();
        func_00208EB0();
        break;

    case 10:
        outcome_bits = scene_ctx->result_flags;
        D_801CEAAB = 0;
        D_801CEAAA = 0;
        D_801CEAA9 = 0;
        D_801CEAA8 = 0;
        if (outcome_bits & 0x800) {
            result_code = 2;
        } else if (outcome_bits != 0) {
            result_code = 1;
        } else if (battle_get_clash_flag_40()) {
            for (member_slot = 1, active_count = 0; member_slot < 100; member_slot++) {
                active_count += g_player_character_records[member_slot].record.primary_class_id != 0;
            }
            result_code = active_count >= 95 ? 6 : 5;
        } else {
            result_code = 5;
        }

        if (g_battle_scene_context->result_code == 0) {
            flag_ptr = &D_80193672;
            *flag_ptr |= 1;
        }
        if (g_battle_scene_context->result_code == 1) {
            flag_ptr = &D_80193673;
            *flag_ptr |= 1;
        }
        flag_ptr = &D_80193670;
        *flag_ptr |= 1;

        side0_leader = battle_roster_find_first_side_zero_with_flag_9();
        if (side0_leader && !side0_leader->hp && !(g_battle_scene_context->field_6089 & 4)) {
            D_80193672 |= 2;
        } else if (side0_leader && battle_actor_has_flag_1(side0_leader) &&
                   !(g_battle_scene_context->field_6089 & 4)) {
            flag_ptr = &D_80193672;
            *flag_ptr |= 4;
        } else if (side0_leader && !battle_actor_has_flag_1(side0_leader) &&
                   (g_battle_scene_context->field_6089 & 4)) {
            flag_ptr = &D_80193672;
            *flag_ptr |= 8;
        }

        side1_leader = battle_roster_find_first_side_one_with_flag_9();
        if (side1_leader && !side1_leader->hp && !(g_battle_scene_context->field_608A & 4)) {
            flag_ptr = &D_80193673;
            *flag_ptr |= 2;
        } else if (side1_leader && battle_actor_has_flag_1(side1_leader) &&
                   !(g_battle_scene_context->field_608A & 4)) {
            flag_ptr = &D_80193673;
            *flag_ptr |= 4;
        } else if (side1_leader && !battle_actor_has_flag_1(side1_leader) &&
                   (g_battle_scene_context->field_608A & 4)) {
            flag_ptr = &D_80193673;
            *flag_ptr |= 8;
        }

        if (battle_get_clash_flag_40()) {
            for (actor_index = 0; actor_index < 20; actor_index++) {
                actor = battle_roster_lookup_actor(actor_index);
                if (actor && battle_actor_is_side_one(actor) &&
                    !battle_actor_is_absent_or_has_flag_0(actor) && !battle_actor_has_flag_1(actor)) {
                    break;
                }
            }
            if (actor_index >= 20) {
                flag_ptr = &D_80193670;
                *flag_ptr |= 0x10;
            }
        }
        inventory_recount_equipped();
        battle_roster_reset_member_fatigue();
        battle_dispatch_state_selector(0x64);
        break;

    case 100:
        return *(u16 *)scene_ctx->field_606C;
    }

    if (result_code != 0) {
        battle_roster_write_back_members();
        battle_write_back_and_query_result_flags();
        if (battle_get_clash_flag_40()) {
            last_secondary_class_id = 0;
            slot = 0;
            /* The source index is still needed here, before the byte is reused for the class ID. */
            roster_address = (u32)g_scenario_character_records;
            prior_squad_source = &g_squad_records[g_battle_side1_source.squad_index];
            for (; slot < 5; slot++) {
                member_index = prior_squad_source->members[slot];
                if (member_index == 0) {
                    continue;
                }
                last_secondary_class_id = g_scenario_character_records[member_index].secondary_class_id;
                bzero((void *)(member_index * sizeof(CharacterRecord) + roster_address),
                                sizeof(CharacterRecord));
            }
            bzero(prior_squad_source, sizeof(*prior_squad_source));
            D_80193671 = 0;
            g_battle_side1_source.squad_index = last_secondary_class_id;
        }
        *(u16 *)g_battle_scene_context->field_606C = result_code;
    }
    return result_code;
}
