#include "common/bcopy.h"
#include "game/battle_scene.h"

void func_00208DC8(void *channel, s32 request);
s32 func_0020BF7C(void);
s32 func_0020BF8C(void);
s32 func_0020F80C(void);
void battle_roster_write_back_members(void);
u32 battle_command_next_offset(u32 offset);
void func_801EFAAC(void);
void *func_80070F30(u32 size);
void *func_800712C4(void *pointer);

extern u8 D_800EB1F0[];
extern u8 D_801E5C70[];

void func_002159D0(void)
{
    s32 cmd_offset;
    s32 selected_offset;
    s32 type_38;
    s32 type_41;
    s32 type_16;
    s32 cmd_type;
    u8 loop_type;
    u8 saved_stream_byte;
    u8 *cmd_entry;
    BattleSceneContext *allocation;
    BattleSceneContext *snapshot;
    BattleCommandStream *stream_ptr;
    BattleCommandStream *stream_base;
    u8 *size_entry;
    BattleCommandStream *selected_stream;
    BattleSceneContext *scene_ctx;
    BattleSceneContext *first_marker_ctx;

    selected_offset = -1;
    if (g_battle_command_stream->length != 0) {
        goto block_2;
    }
    allocation = func_80070F30(sizeof(*allocation));
    /* Keep the clear as a word-array element for KMC memory classification.
     * Loading the copy owner directly here avoids an intervening store between
     * its temporary load and argument move. The allocator still runs first.
     */
    ((s32 *)g_battle_command_stream)[0x205] = 0;
    func_00023460(g_battle_scene_context, snapshot = allocation, sizeof(*snapshot));
    saved_stream_byte = g_battle_command_stream->resolution_byte;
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
block_2:
    if (func_0020F80C() != 0) {
        goto block_24;
    }
    cmd_offset = (s32)g_battle_command_stream->cursor;
    if (cmd_offset < 0) {
        goto block_24;
    }
    type_38 = 0x38;
    type_16 = 0x16;
    type_41 = 0x41;
loop_5:
    stream_base = g_battle_command_stream;
    cmd_entry = (u8 *)stream_base + cmd_offset;
    cmd_type = cmd_entry[0x10];
    if (stream_base->wait_limit < cmd_entry[0x11]) {
        goto block_7;
    }
    selected_offset = -1;
    goto block_23;
block_7:
    if (selected_offset >= 0) {
        goto block_9;
    }
    selected_offset = cmd_offset;
    goto block_11;
block_9:
block_11:
    if (cmd_type == type_38) {
        goto block_23;
    }
    if (cmd_type < 0x39U) {
        if (cmd_type == type_16) {
            goto block_store_type_38;
        }
    } else {
        loop_type = (u8)cmd_type;
        for (;;) {
            if (loop_type != type_41) {
                goto block_20;
            }
            goto block_23;
        }
    }
    goto block_20;
block_store_type_38:
    cmd_entry[0x10] = type_38;
    goto block_19;
block_19:
    size_entry = (u8 *)g_battle_command_stream + cmd_offset;
    size_entry[0x13] = (u8)(size_entry[0x13] + 4);
    goto block_23;
block_20:
    if (D_801E5C70[cmd_type] != 3) {
        goto block_22;
    }
    g_battle_command_stream->commands[cmd_offset] = 0x1E;
    goto block_23;
block_22:
    {
        u8 *field_ptr;

        g_battle_command_stream->commands[cmd_offset] = type_38;
        field_ptr = (u8 *)g_battle_command_stream + cmd_offset;
        field_ptr[0x13] = D_801E5C70[cmd_type];
    }
block_23:
    cmd_offset = (s32)battle_command_next_offset((u32)cmd_offset);
    if (cmd_offset >= 0) {
        goto loop_5;
    }
block_24:
    if (selected_offset < 0) {
        goto block_28;
    }
    g_battle_command_stream->commands[selected_offset] = 0x41;
    stream_ptr = g_battle_command_stream;
    stream_ptr->commands[selected_offset + 1] = stream_ptr->wait_limit;
    selected_stream = g_battle_command_stream;
    {
        s32 selected;

        selected = (s32)selected_stream->cursor;
        if (selected == selected_offset) {
            goto block_27;
        }
        selected_stream->commands[selected_offset + 2] = 0;
    }
block_27:
    first_marker_ctx = g_battle_scene_context;
    first_marker_ctx->field_606E[first_marker_ctx->field_6072] = 2;
    goto block_after_marker;
block_28:
    if (func_0020BF7C() != 0) {
        goto block_30;
    }
    if (func_0020BF8C() == 0) {
        goto block_33;
    }
block_30:
    scene_ctx = g_battle_scene_context;
    if (scene_ctx->field_6086 != 0) {
        goto block_33;
    }
    scene_ctx->field_606E[scene_ctx->field_6072] = 9;
block_after_marker:
    g_battle_scene_context->field_6073 = 0;
    func_00208DC8(D_800EB1F0, 0);
    g_battle_scene_context->field_608C = 1;
    return;
block_33:
    g_battle_scene_context->field_606E[0] = 0;
    g_battle_scene_context->field_6072 = 0;
    g_battle_scene_context->field_608C = 0;
    return;
}
