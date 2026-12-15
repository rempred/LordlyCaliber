/*
 * Battle command encoding and temporary stat changes
 *
 * Turn resolution and strike contact insert events into the same BattleCommandStream. The
 * commands array holds 0x800 bytes. Each record starts with opcode, wait tag and relative
 * delay. A cursor counts bytes from commands[0], while an insertion time counts from the
 * start of playback. func_0021EBBC consumes this format.
 *
 * Keep the size table D_801E5C70, the variable lengths for 0x16 and 0x38, the payload
 * switch in func_0021CBC4 and the playback reader in step when editing a command. A 255
 * unit gap already needs a separate wait record.
 *
 * For temporary stat changes, tune the 0.1f steps in battle_actor_increase_stat_modifier
 * and battle_actor_decrease_stat_modifier. The extra 0.1 deduction for flag 0x10 lives in
 * battle_actor_apply_stat_modifier. STAT_MAX and LUCK_MAX limit the recalculated values on
 * BattleRosterRecord. The CharacterRecord supplies the base each time.
 */
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/battle_clash.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_scene.h"
#include "game/character_record.h"

enum {
    PLAYER_SQUAD_LIMIT = 30,
    CHARACTER_TABLE_CAPACITY = 100,
    STAT_MAX = 999,
    LUCK_MAX = 100
};

extern u8 D_801E5C70[];
static const char D_801E6AE0[40] = "AddTimeTable:!!!!\226\242\222m\202\314\226\275\227\337!!!!!(%d)\n";
static const char D_801E6B08[24] = "\202\240\202\352\201H\202\250\202\251\202\265\202\242\202\274\201I\201I\201H\n";

/* The leading double in the shared pool is 0.1. */
extern const double float_00229ef8;

u32 battle_command_next_offset(u32);
s32 battle_roster_find_actor_index(void *);
void battle_copy_bytes_backward(u8 *dst, u8 *src, s32 bytes);
void func_0021CBC4(int, int, void *, int, int, int, int, int, int);

/* === Command offsets and playback time === */
/*
 * Return the next byte offset or unsigned -1 for an invalid start or a step reaching the
 * end. Opcode zero instead scans directly to the next nonzero byte and assumes such a byte
 * exists.
 */
u32 battle_command_next_offset(u32 offset)
{
    BattleCommandStream *context;
    u8 *record;
    u8 *scan_base;
    u8 type;

    context = g_battle_command_stream;
    if (offset < (u32)context->length) {
        /* The pointer still includes the 0x10 bytes preceding commands. */
        record = (u8 *)context + offset;
        type = record[0x10];
        /* Byte 3 excludes four leading bytes for 0x16 and includes them for 0x38. */
        if (type == 0x16) {
            offset += record[0x13] + 4;
        } else if (type == 0x38) {
            offset += record[0x13];
        } else if (type == 0) {
            scan_base = (u8 *)context;
            do {
                offset++;
            } while (*(u8 *)((u32)scan_base + offset + 0x10) == 0);
            return offset;
        } else {
            offset += D_801E5C70[type];
        }

        if (offset < (u32)g_battle_command_stream->length) {
            return offset;
        }
    }
    return -1;
}

/*
 * Walk from the start to the record before target. Return unsigned -1 for the first record
 * or an empty stream. If target is never reached, return the last offset visited.
 */
u32 battle_command_previous_offset(s32 target)
{
    u32 cursor = 0;
    u32 previous = -1;

    while (cursor < (u32)g_battle_command_stream->length) {
        if (cursor == target) {
            break;
        }
        previous = cursor;
        cursor = battle_command_next_offset(cursor);
    }
    return previous;
}

/*
 * Locate the first record due at or after the requested time without moving playback. An
 * empty stream yields zero. A time past the last command yields the cursor after it.
 */
u32 battle_command_offset_at_time(u32 remaining)
{
    BattleCommandStream *context;
    u32 cursor;
    u32 amount;
    u32 type;

    context = g_battle_command_stream;
    cursor = 0;
    while (cursor < (u32)context->length) {
        amount = context->commands[cursor + 2];
        /* A delay equal to the time left puts the cursor on this record. */
        if (amount >= remaining) {
            break;
        }
        type = context->commands[cursor];
        remaining -= amount;
        switch (type) {
        case 0x16:
            cursor += context->commands[cursor + 3] + 4;
            break;
        case 0x38:
            cursor += context->commands[cursor + 3];
            break;
        default:
            /* Unlike the next offset helper, this walk uses the table for opcode zero. */
            cursor += D_801E5C70[g_battle_command_stream->commands[cursor]];
            break;
        }
        context = g_battle_command_stream;
    }
    return cursor;
}

/*
 * Seek to an absolute time. Store the unconsumed part of the current delay in elapsed,
 * leaving a command due exactly now for playback. An empty stream retains cursor zero.
 */
void battle_command_seek_time(u32 remaining)
{
    BattleCommandStream *context;
    BattleCommandStream *output_context;
    s32 consumed;
    u32 cursor;
    u32 amount;

    context = g_battle_command_stream;
    consumed = 0;
    cursor = 0;
    while (cursor < (u32)context->length) {
        amount = context->commands[cursor + 2];
        if (amount >= remaining) {
            break;
        }
        remaining -= amount;
        consumed += amount;
        cursor = battle_command_next_offset(cursor);
        context = g_battle_command_stream;
    }

    output_context = g_battle_command_stream;
    /* The two parts still add to the requested time even after the last record. */
    output_context->time = consumed + remaining;
    output_context->elapsed = remaining;
    output_context->cursor = cursor;
}

/* === Timed insertion and payload encoding === */
/* Command 0x16 treats payload1 through payload3 as list addresses.
 * Other commands may serialize the low byte of those same words. */
/*
 * Insert command at absolute time delay, after earlier insertions at that same time. Move
 * the suffix once, emit delay records and the payload, then shorten the following delay.
 * The opcode selects the actor and payload words to store. Callers must leave room in the
 * stream.
 */
void func_0021CBC4(
    s32 command,
    s32 delay,
    void *actor,
    s32 payload0,
    s32 payload1,
    s32 payload2,
    s32 payload3,
    s32 payload4,
    s32 payload5)
{
    s32 *list_a_ptr;
    s32 *list_b_ptr;
    s32 *list_c_ptr;
    s32 *scan_ptr;
    s32 list_val;
    s32 list_b_count;
    s32 list_b_size;
    s32 zero_fill_rem;
    u8 fits_single_delay;
    s32 pad_kind;
    s32 pad_marker;
    u8 *list_c_out;
    s32 delay_rem;
    u32 write_offset;
    u8 existing_delay;
    u32 cmd_size;
    u8 *stream_entries;
    u8 *insert_pos;
    BattleCommandStream *stream_ctx;
    u8 *next_entry_ptr;
    u8 *pad_write_ptr;
    u8 *entry_ptr;

    delay_rem = delay;
    stream_entries = g_battle_command_stream->commands;
    switch (command) {
    case 0x16:
        /*
         * For 0x16 reserve 8 + source count + twice the target count before delay padding. The
         * three lists each end with 0xFF.
         */
        cmd_size = 5;
        scan_ptr = (s32 *)payload1 + 1;
        if (*(s32 *)payload1 != -1) {
            do {
                cmd_size += 1;
            } while (*scan_ptr++ != -1);
        }
        cmd_size += 1;
        list_b_size = 0;
        scan_ptr = (s32 *)payload2 + 1;
        if (*(s32 *)payload2 != -1) {
            do {
                list_b_size += 1;
            } while (*scan_ptr++ != -1);
        }
        /* One extra byte per list terminates the targets and their parallel flags. */
        list_b_size += 1;
        cmd_size += list_b_size * 2;
        break;
    case 0x38:
        /* Opcode 0x38 supplies its own total size, including the header and size byte. */
        cmd_size = payload0;
        break;
    default:
        cmd_size = D_801E5C70[command];
        break;
    }

    write_offset = 0;
    while (write_offset < (u32)g_battle_command_stream->length) {
        entry_ptr = (u8 *)(write_offset + (u32)stream_entries);
        existing_delay = entry_ptr[2];
        /* Consume equal delays too, preserving insertion order among simultaneous events. */
        if (delay_rem < (s32)existing_delay) {
            break;
        }
        delay_rem -= existing_delay;
        write_offset = battle_command_next_offset(write_offset);
    }
    if (write_offset >= (u32)g_battle_command_stream->length) {
        write_offset = g_battle_command_stream->length;
    }
    /* Every complete 255 units costs three bytes. A gap of 510 leaves zero on the event. */
    fits_single_delay = delay_rem < 0xFF;
    if (fits_single_delay == 0) {
        cmd_size += (delay_rem / 255) * 3;
    }
    insert_pos = stream_entries + write_offset;
    battle_copy_bytes_backward(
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
            *pad_write_ptr = pad_kind;
            pad_write_ptr += 1;
            write_offset += 3;
            delay_rem -= 0xFF;
            *pad_write_ptr = g_battle_command_stream->wait;
            pad_write_ptr += 1;
            *pad_write_ptr = pad_marker;
            pad_write_ptr += 1;
        } while (delay_rem >= 0xFF);
    }
    /* Write the current wait tag separately from the residual delay in byte 2. */
    stream_entries[write_offset++] = command;
    stream_entries[write_offset++] = g_battle_command_stream->wait;
    stream_entries[write_offset++] = delay_rem;
    switch (command) {
    case 0x16:
        /* This size uses the whole reservation, including any preceding delay records. */
        stream_entries[write_offset++] = cmd_size - 4;
        stream_entries[write_offset++] = payload0;
        list_a_ptr = (s32 *)payload1;
        if (*(s32 *)payload1 != -1) {
            do {
                stream_entries[write_offset++] = *list_a_ptr;
                list_a_ptr += 1;
            } while (*list_a_ptr != -1);
        }
        stream_entries[write_offset++] = 0xFF;
        list_b_ptr = (s32 *)payload2;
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
        /*
         * Write one flag per target even if payload3 is null. Only lists A and B determine
         * length.
         */
        list_c_ptr = (s32 *)payload3;
        if (list_b_count-- != 0) {
            list_c_out = (u8 *)(write_offset + (u32)stream_entries);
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
        stream_entries[write_offset++] = 0xFF;
        break;
    case 0x38:
        stream_entries[write_offset++] = payload0;
        /*
         * A total size of four writes no fill bytes. Smaller sizes fall outside this loop's
         * format.
         */
        zero_fill_rem = payload0 - 5;
        if (zero_fill_rem != -1) {
            do {
                stream_entries[write_offset++] = 0;
                zero_fill_rem -= 1;
            } while (zero_fill_rem != -1);
        }
        break;
    case 0x17:
        /* Single effect with two lists, each containing one ID followed by 0xFF. */
        stream_entries[write_offset++] = payload0;
        stream_entries[write_offset++] = (u8)payload1;
        stream_entries[write_offset++] = (u8)payload2;
        stream_entries[write_offset++] = 0xFF;
        stream_entries[write_offset++] = (u8)payload3;
        stream_entries[write_offset++] = 0xFF;
        break;
    case 0x20:
        /* The group number follows the header directly. */
        stream_entries[write_offset++] = payload0;
        break;
    case 0x1F:
        /*
         * Strike queue entry after the actor ID, in order of consumption by
         * battle_consume_strike_contact. Store kind, amount high and low, parameter, group
         * and extra.
         */
        stream_entries[write_offset++] = battle_roster_find_actor_index(actor);
        stream_entries[write_offset++] = payload0;
        stream_entries[write_offset++] = (u8)payload1;
        stream_entries[write_offset++] = (u8)payload2;
        stream_entries[write_offset++] = (u8)payload3;
        stream_entries[write_offset++] = payload4;
        stream_entries[write_offset++] = payload5;
        break;
    case 0xB:
    case 0xC:
    case 0x10:
    case 0x32:
    case 0x3B:
        /* These commands store an actor index followed by four low bytes. */
        stream_entries[write_offset++] = battle_roster_find_actor_index(actor);
        stream_entries[write_offset++] = payload0;
        stream_entries[write_offset++] = (u8)payload1;
        stream_entries[write_offset++] = (u8)payload2;
        stream_entries[write_offset++] = (u8)payload3;
        break;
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
        stream_entries[write_offset++] = battle_roster_find_actor_index(actor);
        stream_entries[write_offset++] = payload0;
        stream_entries[write_offset++] = (u8)payload1;
        stream_entries[write_offset++] = (u8)payload2;
        break;
    case 0x5:
    case 0x8:
    case 0x9:
    case 0x11:
    case 0x1D:
    case 0x34:
    case 0x39:
        stream_entries[write_offset++] = battle_roster_find_actor_index(actor);
        stream_entries[write_offset++] = payload0;
        stream_entries[write_offset++] = (u8)payload1;
        break;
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
        stream_entries[write_offset++] = battle_roster_find_actor_index(actor);
        stream_entries[write_offset++] = payload0;
        break;
    case 0x1C:
    case 0x22:
    case 0x2C:
    case 0x33:
    case 0x37:
        stream_entries[write_offset++] = battle_roster_find_actor_index(actor);
        break;
    case 0x1E:
    case 0x40:
    case 0x41:
        break;
    default:
        /* An unsupported command stops here after reporting its ID. */
        func_00023940(D_801E6AE0, command);
        for (;;) {
        }
    }

    /*
     * Split the old delay to keep later events at their original times. An insertion seven
     * units into a delay of fifteen leaves eight on its successor.
     */
    if (write_offset < (u32)g_battle_command_stream->length) {
        entry_ptr = (u8 *)(write_offset + (u32)stream_entries);
        if (*(volatile u8 *)(entry_ptr + 2) < delay_rem) {
            func_00023940(D_801E6B08);
            for (;;) {
            }
        }
        next_entry_ptr = (u8 *)(write_offset + (u32)stream_entries);
        next_entry_ptr[2] -= delay_rem;
    }
}

/* === Command entry points === */
/* Insert at time delay with a null actor and all payload words zero, as for 0x41. */
void battle_command_insert_without_actor(int command, int delay)
{
    func_0021CBC4(command, delay, 0, 0, 0, 0, 0, 0, 0);
}

/* Supply just the actor at time delay, as for 0x1C when spending an action. */
void battle_command_insert_actor_only(int command, int delay, void *actor)
{
    func_0021CBC4(command, delay, actor, 0, 0, 0, 0, 0, 0);
}

/* Supply one word at time delay. Group end 0x20 takes its group here and ignores actor. */
void battle_command_insert_1_payload_word(int command, int delay, void *actor, int payload0)
{
    func_0021CBC4(command, delay, actor, payload0, 0, 0, 0, 0, 0);
}

/* Forward two words at time delay, for example the actor mask and selector of 0x1D. */
void battle_command_insert_2_payload_words(int command, int delay, void *actor, int payload0, int payload1)
{
    func_0021CBC4(command, delay, actor, payload0, payload1, 0, 0, 0, 0);
}

/* Forward three words at time delay. Healing 0x18 takes a mask and two amount bytes. */
void battle_command_insert_3_payload_words(int command, int delay, void *actor, int payload0, int payload1, int payload2)
{
    func_0021CBC4(command, delay, actor, payload0, payload1, payload2, 0, 0, 0);
}

/* Forward four words at time delay. In 0x16 the mode precedes three list addresses. */
void battle_command_insert_4_payload_words(int command, int delay, void *actor, int payload0, int payload1, int payload2, int payload3)
{
    func_0021CBC4(command, delay, actor, payload0, payload1, payload2, payload3, 0, 0);
}

/* Forward five words at time delay with the sixth set to zero. The opcode sets the size. */
void battle_command_insert_5_payload_words(int command, int delay, void *actor, int payload0, int payload1, int payload2, int payload3, int payload4)
{
    func_0021CBC4(command, delay, actor, payload0, payload1, payload2, payload3, payload4, 0);
}

/* Forward all six words at time delay, including the final extra byte for 0x1F. */
void battle_command_insert_6_payload_words(int command, int delay, void *actor, int payload0, int payload1, int payload2, int payload3, int payload4, int payload5)
{
    func_0021CBC4(command, delay, actor, payload0, payload1, payload2, payload3, payload4, payload5);
}

/* === Command removal === */
/*
 * Remove the record at byte offset and close the gap. Add its wait tag to byte 1 at the
 * same offset after shifting. The write also occurs on tail removal, beyond the new logical
 * end.
 */
void func_0021D374(u32 offset)
{
    BattleCommandStream *context;
    BattleCommandStream *final_context;
    BattleCommandStream *initial_context;
    u8 *record;
    u32 adjustment;
    u32 cursor;
    u32 size;
    u32 type;

    initial_context = g_battle_command_stream;
    record = (u8 *)initial_context + offset;
    type = record[0x10];
    /*
     * Save the tag at +1 within the record. The delay at +2 is left out of this adjustment.
     */
    adjustment = record[0x11];
    switch (type) {
    case 0x16:
        size = record[0x13] + 4;
        break;
    case 0x38:
        size = record[0x13];
        break;
    default:
        size = D_801E5C70[g_battle_command_stream->commands[offset]];
        break;
    }

    context = g_battle_command_stream;
    cursor = offset;
    if (offset < (u32)context->length - size) {
        do {
            context->commands[cursor] = context->commands[cursor + size];
            context = g_battle_command_stream;
            cursor++;
        } while (cursor < (u32)context->length - size);
    }
    final_context = g_battle_command_stream;
    final_context->length -= size;
    final_context->commands[offset + 1] += adjustment;
}

/* === Temporary battle stats === */
/* View the word at actor offset 0x44 as the accumulated fractional adjustment. */
static inline float *actor_stat_modifier_slot(BattleRosterRecord *actor)
{
    return (float *)&actor->unknown44;
}

/* Return value clamped to the inclusive signed halfword limits. */
static inline s16 clamp_stat(s16 value, s16 minimum, s16 maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value <= maximum) {
        return value;
    }
    return maximum;
}

/*
 * Scale the base by adding its fractional change, truncate to an integer, then narrow to a
 * signed halfword before clamping to [0, maximum].
 */
static inline s16 adjusted_stat(s32 base, float adjustment, s16 maximum)
{
    s16 scaled = (s16)(s32)(base + base * adjustment);

    return clamp_stat(scaled, 0, maximum);
}

/*
 * Add adjustment to the actor's running modifier and rebuild six stats and luck. Each step
 * uses the selected character's original values, so successive steps add without
 * compounding. The accumulated fraction itself has no clamp here.
 */
static void battle_actor_apply_stat_modifier(BattleRosterRecord *actor, float adjustment)
{
    CharacterRecord *character;
    s32 source_index;

    if (battle_actor_is_side_zero(actor)) {
        source_index = g_battle_side0_source.squad_index;
    } else {
        source_index = g_battle_side1_source.squad_index;
    }

    /*
     * Squad indices below 30 use the player table on either side. A member index of 100 or
     * more selects record zero in the chosen table.
     */
    if (source_index < PLAYER_SQUAD_LIMIT) {
        if ((u32)actor->member_index < CHARACTER_TABLE_CAPACITY) {
            character = &g_player_character_records[actor->member_index].record;
        } else {
            character = &g_player_character_records[0].record;
        }
    } else {
        if ((u32)actor->member_index < CHARACTER_TABLE_CAPACITY) {
            character = &g_scenario_character_records[actor->member_index];
        } else {
            character = &g_scenario_character_records[0];
        }
    }

    *actor_stat_modifier_slot(actor) += adjustment;
    adjustment = *actor_stat_modifier_slot(actor);
    /*
     * Flag 0x10 subtracts a tenth only from this calculation. Clearing it restores the
     * stored rate on the next refresh.
     */
    if (battle_actor_has_flag_4(actor)) {
        adjustment -= float_00229ef8;
    }

    /* Read six signed halfwords and the luck byte. HP and max HP do not change here. */
    actor->strength = adjusted_stat((s16)character->strength, adjustment, STAT_MAX);
    actor->vitality = adjusted_stat((s16)character->vitality, adjustment, STAT_MAX);
    actor->intelligence = adjusted_stat((s16)character->intelligence, adjustment, STAT_MAX);
    actor->mentality = adjusted_stat((s16)character->mentality, adjustment, STAT_MAX);
    actor->agility = adjusted_stat((s16)character->agility, adjustment, STAT_MAX);
    actor->dexterity = adjusted_stat((s16)character->dexterity, adjustment, STAT_MAX);
    actor->luck = adjusted_stat(character->luck, adjustment, LUCK_MAX);
}

/* Command 0x29 adds 0.1f to the actor's modifier and recalculates the stats. */
void battle_actor_increase_stat_modifier(void *record)
{
    battle_actor_apply_stat_modifier(record, 0.1f);
}

/* Command 0x2A subtracts 0.1f from the actor's modifier and recalculates the stats. */
void battle_actor_decrease_stat_modifier(void *record)
{
    battle_actor_apply_stat_modifier(record, -0.1f);
}

/* Refresh after a flag change. A zero increment retains earlier increases and decreases. */
void func_0021D7CC(void *record)
{
    battle_actor_apply_stat_modifier(record, 0.0f);
}
