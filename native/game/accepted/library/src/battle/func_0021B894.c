#include "common/types.h"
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
void memset_00023780(void *buffer, s32 bytes);

extern u16 D_800E8100;
extern u8 D_800EB1F0[];
extern u8 D_80193670;
extern u8 D_80193671;
extern u8 D_80193672;
extern u8 D_80193673;
extern u8 D_801936E0;
extern u8 g_scenario_character_records[];
extern u8 g_battle_clash_descriptor;
extern u8 g_battle_side1_source;
extern u8 g_squad_records[];

u16 func_0021B894(s32 arg0)
{
    s32 record_offset;
    s32 member_slot;
    s32 active_count;
    s32 actor_index;
    s32 member_byte_offset;
    u16 outcome_bits;
    u16 result_code;
    s32 step_state;
    u8 dispatch_step;
    u8 member_index;
    u8 last_secondary_class_id;
    u8 side0_flag_val;
    u8 side1_flag_val;
    BattleSceneContext *scene_ctx_active;
    BattleSceneContext *scene_ctx_step0;
    void *prior_squad_source;
    BattleRosterRecord *side0_leader;
    BattleRosterRecord *side1_leader;
    void *actor;
    BattleSceneContext *scene_ctx_step1;
    BattleSceneContext *scene_ctx;
    u8 *state_slot;
    u8 *scenario_roster_bytes;
    volatile u8 *flag_ptr;

    scene_ctx = g_battle_scene_context;
    step_state = scene_ctx->result_phase;
    result_code = 0;
    if ((s32)step_state >= 9) {
        goto block_5;
    }
    if ((s32)step_state >= 2) {
        goto block_23;
    }
    if (step_state == 0) {
        goto block_11;
    }
    if (step_state == 1) {
        goto block_18;
    }
    goto block_92;
block_5:
    if ((s32)step_state >= 0xD) {
        goto block_9;
    }
    if ((s32)step_state >= 0xB) {
        goto block_23;
    }
    if (step_state == 0xA) {
        goto block_44;
    }
    goto block_92;
block_9:
    if (step_state == 0x64) {
        goto block_91;
    }
    goto block_92;
block_11:
    func_00208D80();
    func_002071F4();
    battle_scene_tick_resource_caches();
    if (!(D_800E8100 & 0x1000)) {
        goto block_17;
    }
    if (battle_get_clash_flag_08() != 0) {
        goto block_17;
    }
    if (D_801936E0 != 0) {
        goto block_17;
    }
    scene_ctx_step0 = g_battle_scene_context;
    if (scene_ctx_step0->result_phase != 1) {
        goto block_17;
    }
    if (((BattleSceneContext *)((u8 *)scene_ctx_step0 + scene_ctx_step0->field_6072))->field_606E[0] != 0) {
        goto block_17;
    }
    g_battle_clash_descriptor = (u8)(g_battle_clash_descriptor ^ 0x20);
    func_00208DC8(D_800EB1F0, 0x2D6);
block_17:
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
    goto block_92;
block_18:
    func_00208D80();
    func_00215CF0();
    func_002071F4();
    battle_scene_tick_resource_caches();
    if (!(D_800E8100 & 0x1000)) {
        goto block_42;
    }
    if (battle_get_clash_flag_08() != 0) {
        goto block_42;
    }
    if (D_801936E0 != 0) {
        goto block_42;
    }
    scene_ctx_step1 = g_battle_scene_context;
    if (scene_ctx_step1->result_phase != step_state) {
        goto block_42;
    }
    state_slot = (u8 *)scene_ctx_step1 + scene_ctx_step1->field_6072;
    goto block_40;
block_23:
    func_00208D80();
    dispatch_step = g_battle_scene_context->result_phase;
    if ((u32)(dispatch_step - 2) >= 0xBU) {
        goto block_34;
    }
    switch (dispatch_step) {
case 2:
    func_00217BA8();
    goto block_34;
case 3:
    func_0021840C();
    goto block_34;
case 4:
    func_00218B58();
    goto block_34;
case 5:
    battle_update_post_battle_rewards();
    goto block_34;
case 6:
    battle_update_persuasion_sequence();
    goto block_34;
case 7:
    battle_update_class_change_sequence();
    goto block_34;
case 8:
    battle_update_soldier_promotion_sequence();
    goto block_34;
case 11:
    func_0021A5C8();
    goto block_34;
case 12:
    battle_update_regeneration_sequence();
    }
block_34:
    func_002071F4();
    battle_scene_tick_resource_caches();
    if (g_battle_scene_context->flags_604C & 1) {
        goto block_43;
    }
    if (!(D_800E8100 & 0x1000)) {
        goto block_42;
    }
    if (battle_get_clash_flag_08() != 0) {
        goto block_42;
    }
    if (D_801936E0 != 0) {
        goto block_42;
    }
    scene_ctx_active = g_battle_scene_context;
    if (scene_ctx_active->result_phase != 1) {
        goto block_42;
    }
    state_slot = (u8 *)scene_ctx_active + scene_ctx_active->field_6072;
block_40:
    if (((BattleSceneContext *)state_slot)->field_606E[0] != 0) {
        goto block_42;
    }
    g_battle_clash_descriptor = (u8)(g_battle_clash_descriptor ^ 0x20);
    func_00208DC8(D_800EB1F0, 0x2D6);
block_42:
    func_0021B0A0();
    func_002215D0();
    battle_effect_update_all();
    func_0025FCB4();
    func_0021B438();
    battle_scene_sort_draw_queue();
    func_001FFE80();
block_43:
    func_001F1E18();
    func_00208EB0();
    goto block_92;
block_44:
    outcome_bits = scene_ctx->result_flags;
    *(s8 *)0x801CEAAB = 0;
    *(s8 *)0x801CEAAA = 0;
    *(s8 *)0x801CEAA9 = 0;
    *(s8 *)0x801CEAA8 = 0;
    result_code = 2;
    if (outcome_bits & 0x800) {
        goto block_52;
    }
    result_code = 1;
    if (outcome_bits != 0) {
        goto block_52;
    }
    if (battle_get_clash_flag_40() != 0) {
        member_slot = 1;
        active_count = 0;
        member_byte_offset = 0x38;
loop_48:
        member_slot += 1;
        active_count += (*(u8 *)((s8 *)((member_byte_offset + 0x80190000)) + (0x3BD1))) != 0;
        member_byte_offset += 0x38;
        if (member_slot < 0x64) {
            goto loop_48;
        }
        result_code = 5;
        if (active_count >= 0x5F) {
            result_code = 6;
        }
    } else {
        result_code = 5;
    }
block_52:
    if (g_battle_scene_context->result_code != 0) {
        goto block_54;
    }
    flag_ptr = &D_80193672;
    *flag_ptr = (u8)(*flag_ptr | 1);
block_54:
    if (g_battle_scene_context->result_code != 1) {
        goto block_56;
    }
    flag_ptr = &D_80193673;
    *flag_ptr = (u8)(*flag_ptr | 1);
block_56:
    flag_ptr = &D_80193670;
    *flag_ptr = (u8)(*flag_ptr | 1);
    side0_leader = battle_roster_find_first_side_zero_with_flag_9();
    if (side0_leader == 0) {
        goto block_69;
    }
    if ((side0_leader->hp) != 0) {
        goto block_60;
    }
    if (g_battle_scene_context->field_6089 & 4) {
        goto block_60;
    }
    D_80193672 = (u8)(D_80193672 | 2);
    goto block_69;
block_60:
    if (side0_leader == 0) {
        goto block_69;
    }
    if (battle_actor_has_flag_1(side0_leader) == 0) {
        goto block_64;
    }
    if (g_battle_scene_context->field_6089 & 4) {
        goto block_64;
    }
    flag_ptr = &D_80193672;
    side0_flag_val = *flag_ptr | 4;
    goto block_68;
block_64:
    if (side0_leader == 0) {
        goto block_69;
    }
    if (battle_actor_has_flag_1(side0_leader) != 0) {
        goto block_69;
    }
    if (!(g_battle_scene_context->field_6089 & 4)) {
        goto block_69;
    }
    flag_ptr = &D_80193672;
    side0_flag_val = *flag_ptr | 8;
block_68:
    *flag_ptr = side0_flag_val;
block_69:
    side1_leader = battle_roster_find_first_side_one_with_flag_9();
    if (side1_leader == 0) {
        goto block_82;
    }
    if ((side1_leader->hp) != 0) {
        goto block_73;
    }
    if (g_battle_scene_context->field_608A & 4) {
        goto block_73;
    }
    flag_ptr = &D_80193673;
    side1_flag_val = *flag_ptr | 2;
    goto block_81;
block_73:
    if (side1_leader == 0) {
        goto block_82;
    }
    if (battle_actor_has_flag_1(side1_leader) == 0) {
        goto block_77;
    }
    if (g_battle_scene_context->field_608A & 4) {
        goto block_77;
    }
    flag_ptr = &D_80193673;
    side1_flag_val = *flag_ptr | 4;
    goto block_81;
block_77:
    if (side1_leader == 0) {
        goto block_82;
    }
    if (battle_actor_has_flag_1(side1_leader) != 0) {
        goto block_82;
    }
    if (!(g_battle_scene_context->field_608A & 4)) {
        goto block_82;
    }
    flag_ptr = &D_80193673;
    side1_flag_val = *flag_ptr | 8;
block_81:
    *flag_ptr = side1_flag_val;
block_82:
    if (battle_get_clash_flag_40() == 0) {
        goto block_90;
    }
    for (actor_index = 0; actor_index < 0x14; actor_index++) {
        actor = battle_roster_lookup_actor(actor_index);
        if (actor == 0) {
            continue;
        }
        if (battle_actor_is_side_one(actor) == 0) {
            continue;
        }
        if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
            continue;
        }
        if (battle_actor_has_flag_1(actor) == 0) {
            break;
        }
    }
    if (actor_index < 0x14) {
        goto block_90;
    }
    flag_ptr = &D_80193670;
    *flag_ptr = (u8)(*flag_ptr | 0x10);
block_90:
    inventory_recount_equipped();
    battle_roster_reset_member_fatigue();
    battle_dispatch_state_selector(0x64);
    goto block_92;
block_91:
    return *(u16 *)scene_ctx->field_606C;
block_92:
    if (result_code == 0) {
        goto block_100;
    }
    battle_roster_write_back_members();
    battle_write_back_and_query_result_flags();
    if (battle_get_clash_flag_40() == 0) {
        goto block_99;
    }
    last_secondary_class_id = 0;
    step_state = 0;
    /* The source index is still needed here, before the byte is reused for the class ID. */
    scenario_roster_bytes = g_scenario_character_records;
    prior_squad_source = (g_battle_side1_source * 0x19) + g_squad_records;
    for (; (u32)step_state < 5U; step_state++) {
        member_index = (*(u8 *)((s8 *)(prior_squad_source + step_state) + (2)));
        if (member_index == 0) {
            continue;
        }
        record_offset = member_index * 0x34;
        last_secondary_class_id = g_scenario_character_records[record_offset + 0x12];
        record_offset += (s32)scenario_roster_bytes;
        memset_00023780((void *)record_offset, 0x34);
    }
    memset_00023780(prior_squad_source, 0x19);
    D_80193671 = 0;
    g_battle_side1_source = last_secondary_class_id;
block_99:
    *(u16 *)g_battle_scene_context->field_606C = result_code;
block_100:
    return result_code;
}
