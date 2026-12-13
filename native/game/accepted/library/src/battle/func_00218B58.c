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

void func_00218B58(void)
{
    s32 side0_outcome;
    s32 side1_outcome;
    s32 fade_active;
    s32 secondary_flag;
    s32 anim_id;
    s32 frame_count;
    s32 first_one;
    s32 later_one;
    s32 later_two;
    s32 all_offscreen;
    s32 loop_counter;
    s32 actor_index;
    s32 side_outcome;
    BattleRosterRecord *checked_actor;
    BattleRosterRecord *actor;
    s8 *raised_child_slot;
    s8 *child_slot;
    void *child_pos_ptr;
    Func001F0E64Record *child_anim_record;
    void *primary_child;
    void *child_s0_fwd;
    void *child_s0_back;
    void *child_s1_fwd;
    void *child_s1_back;
    BattleSceneContext *scene_ctx;

    func_0021824C(&side0_outcome, &side1_outcome, &fade_active, &secondary_flag);
    frame_count = g_battle_scene_context->phase_timer;
    actor_index = 0;
    if (frame_count != 0) {
        goto block_28;
    }
    first_one = 1;
loop_2:
    actor = battle_roster_lookup_actor(actor_index);
    if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
        goto block_26;
    }
    if (battle_actor_has_flag_1(actor) != 0) {
        goto block_26;
    }
    if ((actor->hp) != 0) {
        child_slot = (s8 *)actor;
        goto block_10;
    }
    if (g_battle_scene_context->forced_result_mode != first_one) {
        goto block_7;
    }
    if (battle_actor_is_side_zero(actor) != 0) {
        child_slot = (s8 *)actor;
        goto block_10;
    }
block_7:
    if (g_battle_scene_context->forced_result_mode != 2) {
        goto block_26;
    }
    if (battle_actor_is_side_one(actor) == 0) {
        goto block_26;
    }
    child_slot = (s8 *)actor;
block_10:
    loop_counter = (s32)(child_slot + 0xC);
loop_11:
    if (*(void **)child_slot == 0) {
        goto block_25;
    }
    if (battle_actor_is_side_zero(actor) == 0) {
        goto block_16;
    }
    side_outcome = side0_outcome;
    if ((u32)(side_outcome - 1) < 2U) {
        goto block_22;
    }
block_16:
    if (battle_actor_is_side_one(actor) != 0) {
        goto block_18;
    }
    goto block_25;
block_18:
    side_outcome = side1_outcome;
    if ((u32)(side_outcome - 1) >= 2U) {
        goto block_25;
    }
block_22:
    anim_id = 5;
    child_anim_record = (Func001F0E64Record *)((s8 *)(*(void **)child_slot) + 0x44);
    if (side_outcome != first_one) {
        goto block_24;
    }
    anim_id = 0xB;
block_24:
    func_001F0E64(child_anim_record, anim_id);
block_25:
    child_slot += 4;
    if ((u32)child_slot < (u32)loop_counter) {
        goto loop_11;
    }
block_26:
    actor_index += 1;
    if (actor_index >= 0x14) {
        goto block_82;
    }
    goto loop_2;
block_28:
    if (fade_active == 0) {
        goto block_35;
    }
    if (D_801CEAAB == 0xFF) {
        goto block_52;
    }
    loop_counter = frame_count - 0x10;
    frame_count = loop_counter * 4;
    frame_count &= (s32)~frame_count >> 0x1F;
    if (frame_count < 0x100) {
        goto block_32;
    }
    frame_count = 0xFF;
    goto block_34;
block_32:
block_34:
    D_801CEAAB = (u8)frame_count;
    goto block_53;
block_35:
    all_offscreen = 1;
    if (side0_outcome != 0) {
        goto block_37;
    }
    if (side1_outcome == 0) {
        goto block_52;
    }
block_37:
    loop_counter = 0;
loop_38:
    checked_actor = battle_roster_lookup_actor(loop_counter);
    if (battle_actor_is_absent_or_has_flag_0(checked_actor) != 0) {
        goto block_50;
    }
    if (battle_actor_has_flag_1(checked_actor) != 0) {
        goto block_50;
    }
    if ((checked_actor->hp) != 0) {
        goto block_45;
    }
    if (g_battle_scene_context->forced_result_mode != 1) {
        goto block_43;
    }
    if (battle_actor_is_side_zero(checked_actor) != 0) {
        goto block_45;
    }
block_43:
    if (g_battle_scene_context->forced_result_mode != 2) {
        goto block_50;
    }
    if (battle_actor_is_side_one(checked_actor) == 0) {
        goto block_50;
    }
block_45:
    if (battle_actor_is_side_zero(checked_actor) == 0) {
        goto block_47;
    }
    if (((side0_outcome == 0) | (side0_outcome == 3)) != 0) {
        goto block_50;
    }
block_47:
    if (battle_actor_is_side_one(checked_actor) == 0) {
        goto block_49;
    }
    if (((side1_outcome == 0) | (side1_outcome == 3)) != 0) {
        goto block_50;
    }
block_49:
    all_offscreen &= 0 - ((u32)(((*(u16 *)((s8 *)(checked_actor->primary_children[0]) + (0x1C))) + 0x18F) & 0xFFFF) >= 0x2BBU);
block_50:
    loop_counter += 1;
    if (loop_counter < 0x14) {
        goto loop_38;
    }
    if (all_offscreen == 0) {
        goto block_53;
    }
block_52:
    battle_dispatch_state_selector(0xA);
    return;
block_53:
    loop_counter = 0;
    if (side0_outcome != 0) {
        goto block_55;
    }
    if (side1_outcome == 0) {
        goto block_82;
    }
block_55:
    later_one = 1;
    later_two = 2;
loop_56:
    actor = battle_roster_lookup_actor(loop_counter);
    if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
        goto block_81;
    }
    if (battle_actor_has_flag_1(actor) != 0) {
        goto block_81;
    }
    if (battle_actor_has_flag_12(actor) != 0) {
        goto block_81;
    }
    if ((actor->hp) != 0) {
        goto block_64;
    }
    if (g_battle_scene_context->forced_result_mode != later_one) {
        goto block_62;
    }
    if (battle_actor_is_side_zero(actor) != 0) {
        goto block_64;
    }
block_62:
    if (g_battle_scene_context->forced_result_mode != later_two) {
        goto block_81;
    }
    if (battle_actor_is_side_one(actor) == 0) {
        goto block_81;
    }
block_64:
    actor_index = (s32)(battle_art_get_movement_speed_1((actor->primary_class_id.word), (actor->secondary_class_id.word)) / 2.0f);
    raised_child_slot = (s8 *)actor;
loop_65:
    if ((*(void **)((s8 *)(raised_child_slot) + (0))) == 0) {
        goto block_80;
    }
    if (battle_actor_is_side_zero(actor) == 0) {
        goto block_71;
    }
    if (side0_outcome != later_one) {
        goto block_69;
    }
    child_s0_fwd = (*(void **)((s8 *)(raised_child_slot) + (0)));
    (*(u16 *)((s8 *)(child_s0_fwd) + (0x1C))) = (u16)((*(u16 *)((s8 *)(child_s0_fwd) + (0x1C))) + actor_index);
block_69:
    if (side0_outcome != later_two) {
        goto block_79;
    }
    child_s0_back = (*(void **)((s8 *)(raised_child_slot) + (0)));
    (*(u16 *)((s8 *)(child_s0_back) + (0x1C))) = (u16)((*(u16 *)((s8 *)(child_s0_back) + (0x1C))) - actor_index);
    goto block_79;
block_71:
    if (side1_outcome != later_one) {
        goto block_73;
    }
    child_s1_fwd = (*(void **)((s8 *)(raised_child_slot) + (0)));
    (*(u16 *)((s8 *)(child_s1_fwd) + (0x1C))) = (u16)((*(u16 *)((s8 *)(child_s1_fwd) + (0x1C))) - actor_index);
block_73:
    if (side1_outcome != later_two) {
        goto block_75;
    }
    child_s1_back = (*(void **)((s8 *)(raised_child_slot) + (0)));
    (*(u16 *)((s8 *)(child_s1_back) + (0x1C))) = (u16)((*(u16 *)((s8 *)(child_s1_back) + (0x1C))) + actor_index);
block_75:
    if (fade_active == 0) {
        goto block_79;
    }
    if (secondary_flag != 0) {
        goto block_79;
    }
    if (side1_outcome == 0) {
        goto block_79;
    }
    side_outcome = *(u8 *)((s8 *)(actor) + (0xAB));
    side_outcome -= 4;
    if (side_outcome < 0) {
        side_outcome = 0;
    }
    (*(u8 *)((s8 *)(actor) + (0xAC))) = (u8)side_outcome;
    (*(u8 *)((s8 *)(actor) + (0xAB))) = (u8)side_outcome;
block_79:
    primary_child = (*(void **)((s8 *)(raised_child_slot) + (0)));
    (*(u16 *)((s8 *)((*(void **)((s8 *)(raised_child_slot) + (0)))) + (0x1E))) = (u16)(s32)func_001FF7EC((s16)(*(u16 *)((s8 *)(primary_child) + (0x1C))), (*(s16 *)((s8 *)(primary_child) + (0x20))));
    (*(u16 *)((s8 *)((*(void **)((s8 *)(raised_child_slot) + (0xC)))) + (0x1C))) = (u16)(*(u16 *)((s8 *)((*(void **)((s8 *)(raised_child_slot) + (0)))) + (0x1C)));
    (*(u16 *)((s8 *)((*(void **)((s8 *)(raised_child_slot) + (0xC)))) + (0x1E))) = (u16)(*(u16 *)((s8 *)((*(void **)((s8 *)(raised_child_slot) + (0)))) + (0x1E)));
    child_pos_ptr = (*(void **)((s8 *)(raised_child_slot) + (0)));
    (*(s32 *)((s8 *)(child_pos_ptr) + (4))) = (s32)((s16)(*(u16 *)((s8 *)(child_pos_ptr) + (0x1C))) * 0x1E);
block_80:
    raised_child_slot += 4;
    if ((u32)raised_child_slot < (u32)((s8 *)actor + 0xC)) {
        goto loop_65;
    }
block_81:
    loop_counter += 1;
    if (loop_counter < 0x14) {
        goto loop_56;
    }
block_82:
    scene_ctx = g_battle_scene_context;
    scene_ctx->phase_timer = scene_ctx->phase_timer + 1;
    return;
}
