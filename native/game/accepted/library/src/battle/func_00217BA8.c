#include "common/bcopy.h"
#include "game/battle_clash.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"

void func_0020019C(void);
void func_0020BD5C(s32 selector);
s32 func_0020BFE4(void);
void func_002159D0(void);
void battle_roster_write_back_members(void);
void func_801EFAAC(void);
void *func_80070F30(u32 requested);
void *func_800712C4(void *pointer);

extern u16 D_800E8100;
extern u8 D_801CEAAB;
extern s8 D_801CEAAC;
extern s8 D_801CEAAD;
extern s8 D_801CEAAE;
extern u16 D_801D0758;
extern s16 D_801D075A;
extern s16 D_801D075C;
extern s16 D_801D075E;
extern s16 D_801D0760;

void func_00217BA8(void)
{
    s32 transition_frame;
    BattleRosterRecord *side0_leader;
    BattleRosterRecord *side1_leader;
    s32 frame_count;
    s32 hold_duration;
    u16 right_x;
    u16 left_x;
    u16 *timer_x;
    u8 fade_alpha;
    u8 saved_stream_byte;
    u8 state_byte_side0;
    u8 state_byte_side1;
    BattleSceneContext *scene_ctx_fade;
    BattleSceneContext *scene_ctx_slide;
    BattleSceneContext *scene_ctx_copy;
    BattleSceneContext *snapshot;
    BattleSceneContext *scene_ctx_input;
    BattleSceneContext *scene_ctx_alt;
    BattleSceneContext *scene_ctx_side0;
    BattleSceneContext *scene_ctx_side1;
    BattleSceneContext *scene_ctx;
    u8 *state_slot;

    scene_ctx = g_battle_scene_context;
    if (scene_ctx->phase_timer == 0) {
        D_801D0758 = 0x143;
        D_801D075A = 0x10;
        D_801D075C = -0x83;
        D_801D075E = 0x98;
        D_801D0760 = 0;
        D_801CEAAB = 0;
        D_801CEAAE = 0;
        D_801CEAAD = 0;
        D_801CEAAC = 0;
        scene_ctx->field_6089 = 0U;
        g_battle_scene_context->field_608A = 0U;
        side0_leader = battle_roster_find_first_side_zero_with_flag_9();
        if ((side0_leader != 0) && (battle_actor_has_flag_1(side0_leader) != 0)) {
            scene_ctx_side0 = g_battle_scene_context;
            scene_ctx_side0->field_6089 = (u8)(scene_ctx_side0->field_6089 | 4);
        }
        side1_leader = battle_roster_find_first_side_one_with_flag_9();
        if ((side1_leader != 0) && (battle_actor_has_flag_1(side1_leader) != 0)) {
            scene_ctx_side1 = g_battle_scene_context;
            scene_ctx_side1->field_608A = (u8)(scene_ctx_side1->field_608A | 4);
        }
    }
    frame_count = g_battle_scene_context->phase_timer;
    if (frame_count < 0x10) {
        D_801CEAAB = (u8)(frame_count * 0xC);
        goto block_23;
    }
    if (func_0020BFE4() != 0) {
        hold_duration = 0x3C;
    } else {
        hold_duration = 0x1E;
    }
    scene_ctx_slide = g_battle_scene_context;
    timer_x = &D_801D0758;
    left_x = *timer_x;
    left_x += 0xE;
    left_x -= scene_ctx_slide->phase_timer;
    *timer_x = left_x;
    if ((s16)left_x < 0xAA) {
        *timer_x = 0xAAU;
    }
    right_x = D_801D075C;
    right_x -= 0xE;
    right_x += scene_ctx_slide->phase_timer;
    D_801D075C = right_x;
    if ((s16)right_x >= 0x17) {
        D_801D075C = 0x16U;
    }
    transition_frame = hold_duration + 0x10;
    scene_ctx_slide->flags_604C = scene_ctx_slide->flags_604C | 1;
    if (scene_ctx_slide->phase_timer == transition_frame) {
        snapshot = func_80070F30(sizeof(*snapshot));
        scene_ctx_copy = g_battle_scene_context;
        /* Transfer experiment from 158E4: identical real operations in both
         * arms; the owner bit has no inferred meaning. Keep the owner read
         * after allocation.
         */
        if ((u32)scene_ctx_copy & 1) {
            g_battle_command_stream->length = 0;
            func_00023460(scene_ctx_copy, snapshot, sizeof(*snapshot));
            saved_stream_byte = g_battle_command_stream->resolution_byte;
        } else {
            g_battle_command_stream->length = 0;
            func_00023460(scene_ctx_copy, snapshot, sizeof(*snapshot));
            saved_stream_byte = g_battle_command_stream->resolution_byte;
        }
        func_801EFAAC();
        g_battle_command_stream->resolution_byte = saved_stream_byte;
        func_00023460(snapshot->roster, g_battle_scene_context->roster, sizeof(snapshot->roster));
        func_00023460(snapshot->field_1524, g_battle_scene_context->field_1524, sizeof(snapshot->field_1524));
        func_00023460(&snapshot->root_node, &g_battle_scene_context->root_node,
                      sizeof(snapshot->root_node) + sizeof(snapshot->field_5134));
        func_00023460(snapshot->field_52C0, g_battle_scene_context->field_52C0, sizeof(snapshot->field_52C0));
        g_battle_scene_context->field_56C0 = snapshot->field_56C0;
        func_800712C4(snapshot);
        battle_roster_write_back_members();
        func_0020019C();
    }
    scene_ctx_fade = g_battle_scene_context;
    if (transition_frame < scene_ctx_fade->phase_timer) {
        fade_alpha = D_801CEAAB;
        *(s32 *)((u8 *)scene_ctx_fade + 0x604C) = *(s32 *)((u8 *)scene_ctx_fade + 0x604C) & ~1;
        D_801D0760 = 1;
        if (fade_alpha < 5U) {
            D_801CEAAB = 0U;
        } else {
            D_801CEAAB = (u8)(fade_alpha - 5);
        }
        if (D_801CEAAB == 0) {
            func_0020BD5C(1);
            return;
        }
        goto block_23;
    }
block_23:
    scene_ctx_input = g_battle_scene_context;
    if (scene_ctx_input->phase_timer >= 0x10) {
        if (D_800E8100 & 0x8010) {
            state_slot = (u8 *)scene_ctx_input + scene_ctx_input->field_6072;
            state_byte_side0 = ((BattleSceneContext *)state_slot)->field_606E[0];
            if (((state_byte_side0 != 2) & (state_byte_side0 != 9)) && (g_battle_side0_source.squad_index < 0x1EU)) {
                ((BattleSceneContext *)state_slot)->field_606E[0] = 1U;
                g_battle_scene_context->field_608B = 0;
                goto block_31;
            }
        }
        if (D_800E8100 & 0x2020) {
            scene_ctx_alt = g_battle_scene_context;
            state_slot = (u8 *)scene_ctx_alt + scene_ctx_alt->field_6072;
            state_byte_side1 = ((BattleSceneContext *)state_slot)->field_606E[0];
            if ((state_byte_side1 != 2) & (state_byte_side1 != 9)) {
                ((BattleSceneContext *)state_slot)->field_606E[0] = 1U;
                g_battle_scene_context->field_608B = 1;
block_31:
                func_002159D0();
            }
        }
    }
    g_battle_scene_context->phase_timer = g_battle_scene_context->phase_timer + 1;
}
