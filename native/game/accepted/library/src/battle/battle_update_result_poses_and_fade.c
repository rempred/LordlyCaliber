/*
 * Run result phase 3. Set child poses from the side outcomes, time
 * the fade and hold with phase_timer, then dispatch phase 4 or 10.
 */
#include "common/types.h"
#include "game/battle_scene.h"
#include "game/battle_record_flag.h"
#include "game/combat_selector.h"

void battle_dispatch_state_selector(s32 selector);
s32 battle_get_clash_flag_08(void);
s32 battle_get_session_flags(void);
s32 func_0020BFE4(void);
void *battle_roster_lookup_actor(unsigned int index);
void func_0021824C(s32 *, s32 *, s32 *, s32 *);
struct TerminalBridgeState;
void func_0021EAF0(struct TerminalBridgeState *);
s32 battle_write_back_and_query_result_flags(void);

extern u8 D_801CEAAB;
extern u8 D_801CEAAC;
extern u8 D_801CEAAD;
extern u8 D_801CEAAE;
extern u16 D_801D0758;
extern volatile u16 D_801D075C;

void func_0021840C(void)
{
    s32 side0_outcome;
    s32 side1_outcome;
    s32 outcome_flag_a;
    s32 outcome_flag_b;
    s32 next_step;
    s16 child_anim_state;
    s32 child_state;
    s32 frame_count;
    s32 is_idle_anim;
    s32 clear_index;
    s32 child_idx;
    s32 actor_idx;
    s32 hold_frames;
    s32 state_20;
    s32 state_22;
    s32 terminal_state;
    u32 flags_604C;
    s32 elapsed_frames;
    s32 fade_alpha;
    u16 result_flags;
    s8 *child_slots_end;
    void **clear_actor;
    void **actor;
    s8 *child_slot;
    s8 *anim_slot;
    void *child_ptr;
    BattleSceneContext *battle_state;
    void *anim_child;
    BattleSceneContext *scene_ctx;

    if (func_0020BFE4() != 0) {
        hold_frames = 0x3C;
    } else {
        hold_frames = 0x1E;
    }
    scene_ctx = g_battle_scene_context;
    if (scene_ctx->phase_timer == 0) {
        D_801CEAAE = 0;
        D_801CEAAD = 0;
        D_801CEAAC = 0;
        D_801CEAAB = 0;
    }
    scene_ctx->phase_timer = scene_ctx->phase_timer + 1;
    func_0021824C(&side0_outcome, &side1_outcome, &outcome_flag_a, &outcome_flag_b);
    if (g_battle_scene_context->phase_timer < 0x4C) {
        actor_idx = 0;
        state_20 = 0x20;
        state_22 = 0x22;
        terminal_state = 3;
        do {
            actor = battle_roster_lookup_actor(actor_idx);
            if ((battle_actor_is_absent_or_has_flag_0(actor) == 0) && (battle_actor_has_flag_1(actor) == 0)) {
                func_0021EAF0((struct TerminalBridgeState *)actor);
                child_idx = 0;
                child_slot = (s8 *)actor;
                do {
                    child_ptr = *(void **)child_slot;
                    if (child_ptr != 0) {
                        child_state = (*(s16 *)((s8 *)(child_ptr) + (0x48)));
                        if (child_state == state_20) {
                            child_ptr += 0x44;
                            func_001F0E64(child_ptr, 0x21);
                            child_ptr = *(void **)child_slot;
                            child_state = (*(s16 *)((s8 *)child_ptr + 0x48));
                        }
                        if (child_state == state_22) {
                            child_ptr += 0x44;
                            func_001F0E64(child_ptr, 0x23);
                        }
                    }
                    child_idx += 1;
                    child_slot += 4;
                } while (child_idx < 3);
                anim_slot = (s8 *)actor;
                child_slots_end = anim_slot + 0xC;
                do {
                    anim_child = *(void **)anim_slot;
                    if (anim_child != 0) {
                        child_anim_state = *(s16 *)((s8 *)anim_child + 0x48);
                        is_idle_anim = 0;
                        if (child_anim_state < 5) {
                            is_idle_anim = 1;
                        } else {
                            result_flags = (u16)(child_anim_state - 0x32);
                            if (result_flags < 5U) {
                                is_idle_anim = 1;
                            }
                        }
                        if (is_idle_anim != 0) {
                            if (battle_actor_is_side_zero(actor) != 0) {
                                if (side0_outcome == 0) {
                                    func_001F0E64((Func001F0E64Record *)((s8 *)(*(void **)anim_slot) + 0x44), 8);
                                } else if (side0_outcome == terminal_state) {
                                    func_001F0E64((Func001F0E64Record *)((s8 *)(*(void **)anim_slot) + 0x44), 0x24);
                                }
                            } else if (side1_outcome == 0) {
                                func_001F0E64((Func001F0E64Record *)((s8 *)(*(void **)anim_slot) + 0x44), 8);
                            } else if (side1_outcome == terminal_state) {
                                func_001F0E64((Func001F0E64Record *)((s8 *)(*(void **)anim_slot) + 0x44), 0x24);
                            }
                        }
                    }
                    anim_slot += 4;
                } while ((u32)anim_slot < (u32)child_slots_end);
            }
            actor_idx += 1;
        } while (actor_idx < 0x14);
    }
    battle_state = g_battle_scene_context;
    frame_count = battle_state->phase_timer;
    if (frame_count < 0x10) {
        D_801CEAAB = (u8)(frame_count * 0xC);
        return;
    }
    if (frame_count < hold_frames) {
        battle_state->flags_604C = battle_state->flags_604C | 1;
        return;
    }
    if (frame_count < (hold_frames + 0x10)) {
        elapsed_frames = frame_count - hold_frames;
        frame_count = 0x10;
        frame_count -= elapsed_frames;
        fade_alpha = frame_count * 0xC;
        fade_alpha &= (s32)~fade_alpha >> 0x1F;
        if (fade_alpha >= 0x100) {
            fade_alpha = 0xFF;
        }
        child_ptr = &D_801D0758;
        frame_count = *(u16 *)child_ptr;
        frame_count += 0x11;
        elapsed_frames = battle_state->phase_timer - hold_frames;
        frame_count -= elapsed_frames;
        *(u16 *)child_ptr = (u16)frame_count;
        frame_count = *(u16 *)&D_801D075C;
        frame_count -= 0x11;
        elapsed_frames = battle_state->phase_timer - hold_frames;
        frame_count += elapsed_frames;
        D_801D075C = (u16)frame_count;
        flags_604C = ((volatile BattleSceneContext *)battle_state)->flags_604C;
        D_801CEAAB = (u8)fade_alpha;
        flags_604C &= 0xFFFFFFFEU;
        battle_state->flags_604C = flags_604C;
        return;
    }
    if (((battle_get_session_flags() != 0) || (battle_get_clash_flag_08() != 0)) && (g_battle_scene_context->forced_result_mode == 1)) {
        clear_index = 0;
        do {
            clear_actor = battle_roster_lookup_actor(clear_index);
            if (clear_actor != 0) {
                if (battle_actor_is_side_zero(clear_actor) != 0) {
                    ((BattleRosterRecord *)clear_actor)->hp = 0;
                }
            }
            clear_index += 1;
        } while (clear_index < 0x14);
        g_battle_scene_context->result_flags = battle_write_back_and_query_result_flags();
    }
    result_flags = g_battle_scene_context->result_flags;
    next_step = 4;
    if (result_flags != 0) {
        if (!(result_flags & 0x800)) {
            next_step = 0xA;
        }
    }
    battle_dispatch_state_selector(next_step);
}
