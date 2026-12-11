#include "game/battle_scene.h"

void func_0021D374(u32 offset)
{
    BattleCommandStream *context;
    BattleCommandStream *final_context;
    u8 *final_record;
    BattleCommandStream *initial_context;
    BattleCommandStream *regular_context;
    u8 *regular_record;
    u8 *record;
    u32 adjustment;
    u32 cursor;
    u32 size;
    u32 type;

    initial_context = g_battle_command_stream;
    record = (u8 *)initial_context + offset;
    type = record[0x10];
    adjustment = record[0x11];
    if (type == 0x16) {
        goto type_16;
    }
    if (type == 0x38) {
        goto type_38;
    }
    goto regular;

type_16:
    size = record[0x13] + 4;
    goto shift;

type_38:
    size = record[0x13];
    goto shift;

regular:
    regular_context = g_battle_command_stream;
    regular_record = (u8 *)regular_context + offset;
    size = ((u8 *)0x801E5C70)[regular_record[0x10]];

shift:
    context = g_battle_command_stream;
    cursor = offset;
    if (offset < (u32)context->length - size) {
        do {
            u8 *destination;
            u8 *source;
            u32 source_offset;

            source_offset = cursor + size;
            source = (u8 *)context + source_offset;
            destination = (u8 *)context + cursor;
            destination[0x10] = source[0x10];
            context = g_battle_command_stream;
            cursor++;
        } while (cursor < (u32)context->length - size);
    }
    final_context = g_battle_command_stream;
    final_context->length -= size;
    final_record = (u8 *)final_context + offset;
    final_record[0x11] += adjustment;
}
