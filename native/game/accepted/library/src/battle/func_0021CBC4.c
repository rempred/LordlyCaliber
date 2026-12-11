#include "common/syncprintf.h"
#include "game/battle_scene.h"

extern s32 battle_roster_find_actor_index(void *);
extern void func_001CD01C(void *, void *, s32);
extern u32 func_801D96A0(u32);
extern u8 D_801E6AE0[];
extern u8 D_801E6B08[];

/* Command 0x16 reads three list addresses from payload words 5 through 7.
 * Other commands may serialize the low byte of those same words. */
void func_0021CBC4(
    s32 arg0,
    s32 arg1,
    void *arg2,
    s32 arg3,
    s32 arg4,
    s32 arg5,
    s32 arg6,
    s32 arg7,
    s32 arg8)
{
    volatile u8 stack_pad[8];
    s32 *list_a_ptr;
    s32 *list_b_ptr;
    s32 *list_c_ptr;
    s32 *scan_ptr;
    s32 list_val;
    s32 list_b_count;
    s32 arg5_count;
    s32 zero_fill_rem;
    u8 fits_single_delay;
    s32 pad_kind;
    s32 pad_marker;
    u8 *list_c_out;
    u8 *tail_byte_ptr;
    s32 delay_rem;
    s32 tail_byte_val;
    u32 write_offset;
    u8 existing_delay;
    u32 cmd_size;
    u8 *stream_entries;
    u8 *insert_pos;
    BattleCommandStream *stream_ctx;
    u8 *next_entry_ptr;
    u8 *pad_write_ptr;
    u8 *entry_ptr;

    delay_rem = arg1;
    stream_entries = g_battle_command_stream->commands;
    if (arg0 == 0x16) {
        goto type_16_size;
    }
    cmd_size = arg3;
    if (arg0 == 0x38) {
        goto size_done;
    }
    goto regular_size;

type_16_size:
    cmd_size = 5;
    scan_ptr = (s32 *)arg4 + 1;
    if (*(s32 *)arg4 != -1) {
        do {
            cmd_size += 1;
        } while (*scan_ptr++ != -1);
    }
    cmd_size += 1;
    arg5_count = 0;
    scan_ptr = (s32 *)arg5 + 1;
    if (*(s32 *)arg5 != -1) {
        do {
            arg5_count += 1;
        } while (*scan_ptr++ != -1);
    }
    arg5_count += 1;
    cmd_size += arg5_count * 2;
    goto size_done;

regular_size:
    cmd_size = *(u8 *)(arg0 + 0x801E5C70);

size_done:
    write_offset = 0;
    if ((u32)g_battle_command_stream->length == 0) {
        goto set_to_end;
    }
loop_13:
    entry_ptr = (u8 *)((s32)write_offset - -(u32)stream_entries);
    existing_delay = *(u8 *)(entry_ptr + 2);
    if (delay_rem < (s32)existing_delay) {
        goto check_cursor;
    }
    delay_rem -= existing_delay;
    write_offset = func_801D96A0(write_offset);
    if (write_offset < (u32)g_battle_command_stream->length) {
        goto loop_13;
    }
check_cursor:
    if (write_offset >= (u32)g_battle_command_stream->length) {
set_to_end:
        write_offset = g_battle_command_stream->length;
    }
    fits_single_delay = delay_rem < 0xFF;
    if (fits_single_delay == 0) {
        cmd_size += (delay_rem / 255) * 3;
    }
    insert_pos = stream_entries + write_offset;
    func_001CD01C(
        insert_pos + cmd_size,
        insert_pos,
        (u32)g_battle_command_stream->length - write_offset);
    stream_ctx = g_battle_command_stream;
    stream_ctx->length += cmd_size;
    if (fits_single_delay == 0) {
        pad_kind = 0x1E;
        pad_marker = 0xFF;
        pad_write_ptr = insert_pos;
        do {
            *(u8 *)pad_write_ptr = pad_kind;
            pad_write_ptr += 1;
            write_offset += 3;
            delay_rem -= 0xFF;
            *(u8 *)pad_write_ptr = g_battle_command_stream->wait;
            pad_write_ptr += 1;
            *(u8 *)pad_write_ptr = pad_marker;
            pad_write_ptr += 1;
        } while (delay_rem >= 0xFF);
    }
    stream_entries[write_offset++] = arg0;
    stream_entries[write_offset++] = g_battle_command_stream->wait;
    stream_entries[write_offset++] = delay_rem;
    switch (arg0) {
    case 0x16:
        stream_entries[write_offset++] = cmd_size - 4;
        stream_entries[write_offset++] = arg3;
        list_a_ptr = (s32 *)arg4;
        if (*(s32 *)arg4 != -1) {
            do {
                stream_entries[write_offset++] = *list_a_ptr;
                list_a_ptr += 1;
            } while (*list_a_ptr != -1);
        }
        stream_entries[write_offset++] = 0xFF;
        list_b_ptr = (s32 *)arg5;
        list_b_count = 0;
        if (*list_b_ptr != -1) {
            do {
                list_val = *list_b_ptr;
                list_b_ptr += 1;
                stream_entries[write_offset++] = list_val;
                list_b_count += 1;
            } while (*list_b_ptr != -1);
        }
        stream_entries[write_offset++] = 0xFF;
        list_c_ptr = (s32 *)arg6;
        if (list_b_count-- != 0) {
            list_c_out = (u8 *)((s32)write_offset - -(u32)stream_entries);
            do {
                if (list_c_ptr != 0) {
                    list_val = *list_c_ptr;
                    list_c_ptr += 1;
                    write_offset += 1;
                    *list_c_out = list_val;
                    list_c_out += 1;
                } else {
                    *list_c_out = 0;
                    list_c_out += 1;
                    write_offset += 1;
                }
            } while (list_b_count-- != 0);
        }
        tail_byte_ptr = stream_entries + write_offset;
        tail_byte_val = 0xFF;
        goto block_51;
    case 0x38:
        stream_entries[write_offset++] = arg3;
        zero_fill_rem = arg3 - 5;
        if (zero_fill_rem != -1) {
            do {
                stream_entries[write_offset++] = 0;
                zero_fill_rem -= 1;
            } while (zero_fill_rem != -1);
        }
        goto block_54;
    case 0x17:
        stream_entries[write_offset++] = arg3;
        stream_entries[write_offset++] = (u8)arg4;
        stream_entries[write_offset++] = (u8)arg5;
        stream_entries[write_offset++] = 0xFF;
        stream_entries[write_offset++] = (u8)arg6;
        stream_entries[write_offset++] = 0xFF;
        goto block_54;
    case 0x20:
        stream_entries[write_offset++] = arg3;
        goto block_54;
    case 0x1F:
        stream_entries[write_offset++] = battle_roster_find_actor_index(arg2);
        stream_entries[write_offset++] = arg3;
        stream_entries[write_offset++] = (u8)arg4;
        stream_entries[write_offset++] = (u8)arg5;
        stream_entries[write_offset++] = (u8)arg6;
        stream_entries[write_offset++] = arg7;
        stream_entries[write_offset++] = arg8;
        goto block_54;
    case 0xB:
    case 0xC:
    case 0x10:
    case 0x32:
    case 0x3B:
        stream_entries[write_offset++] = battle_roster_find_actor_index(arg2);
        stream_entries[write_offset++] = arg3;
        stream_entries[write_offset++] = (u8)arg4;
        stream_entries[write_offset++] = (u8)arg5;
        stream_entries[write_offset++] = (u8)arg6;
        goto block_54;
    case 0x2:
    case 0x3:
    case 0x4:
    case 0x6:
    case 0x7:
    case 0xA:
    case 0x18:
    case 0x1A:
    case 0x21:
    case 0x36:
        stream_entries[write_offset++] = battle_roster_find_actor_index(arg2);
        stream_entries[write_offset++] = arg3;
        stream_entries[write_offset++] = (u8)arg4;
        stream_entries[write_offset++] = (u8)arg5;
        goto block_54;
    case 0x5:
    case 0x8:
    case 0x9:
    case 0x11:
    case 0x1D:
    case 0x34:
    case 0x39:
        stream_entries[write_offset++] = battle_roster_find_actor_index(arg2);
        stream_entries[write_offset++] = arg3;
        stream_entries[write_offset++] = (u8)arg4;
        goto block_54;
    case 0x1:
    case 0xD:
    case 0xE:
    case 0xF:
    case 0x12:
    case 0x13:
    case 0x14:
    case 0x15:
    case 0x19:
    case 0x1B:
    case 0x23:
    case 0x24:
    case 0x25:
    case 0x26:
    case 0x27:
    case 0x28:
    case 0x29:
    case 0x2A:
    case 0x2B:
    case 0x2D:
    case 0x2E:
    case 0x2F:
    case 0x30:
    case 0x31:
    case 0x35:
    case 0x3A:
    case 0x3C:
    case 0x3D:
    case 0x3E:
    case 0x3F:
        stream_entries[write_offset++] = battle_roster_find_actor_index(arg2);
        stream_entries[write_offset++] = arg3;
        goto block_54;
    case 0x1C:
    case 0x22:
    case 0x2C:
    case 0x33:
    case 0x37:
        tail_byte_val = battle_roster_find_actor_index(arg2);
        tail_byte_ptr = stream_entries + write_offset;
        goto block_51;
    case 0x1E:
    case 0x40:
    case 0x41:
        goto block_54;
block_51:
        *tail_byte_ptr = tail_byte_val;
        write_offset += 1;
        goto block_54;
    default:
        func_00093540((const char *)D_801E6AE0, arg0);
loop_53:
        goto loop_53;
    }

block_54:
    if (write_offset < (u32)g_battle_command_stream->length) {
        entry_ptr = (u8 *)(write_offset + (u32)stream_entries);
        if (*(volatile u8 *)(entry_ptr + 2) < delay_rem) {
            func_00093540((const char *)D_801E6B08);
loop_57:
            goto loop_57;
        }
        next_entry_ptr = (u8 *)((s32)write_offset - -(u32)stream_entries);
        next_entry_ptr[2] -= delay_rem;
    }
}
