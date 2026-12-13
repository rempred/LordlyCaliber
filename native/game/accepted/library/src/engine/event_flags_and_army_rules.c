/*
 * Campaign rules shared by story events and army management
 *
 * g_chaos_frame holds the current byte value. Event tests read packed bits at
 * 0x80193686 and dated events use six byte rows in D_80197810. Scenario cleanup
 * touches separate character, soldier, squad and legion arrays.
 *
 * Change the bounds in chaos_frame_adjust for signed adjustments. The calendar
 * initializers seed 50 and the interpreter can write the byte directly. Editing the
 * groups in class_ids_are_equivalent affects both scripted class removal and
 * promotion. For cleanup changes, check the different row ranges in
 * army_clear_scenario_records.
 */

#include "common/types.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/class_comparison.h"

typedef struct {
    u8 id, field_01;
    u16 date;
    u8 date_02, date_03;
} DatedEntry;

extern u8 g_chaos_frame;
extern u8 D_80197810[][6];
extern u16 g_calendar_date[];
extern u8 g_event_flags[];
extern u16 D_801953F4[];

extern void bzero(void *destination, s32 size);

/* === Chaos frame and event dates === */

/*
 * Add signed delta to the current chaos frame and store the result clamped to the
 * inclusive range 0 through 100.
 */
void chaos_frame_adjust(s8 delta) {
    u8 *frame = &g_chaos_frame;
    /* Widen first so a negative change can fall below zero before the clamp. */
    s16 adjusted = *frame;

    adjusted += delta;

    if (adjusted < 0) {
        *frame = 0;
    } else if (adjusted > 100) {
        *frame = 100;
    } else {
        *frame = adjusted;
    }
}

/*
 * Write id and the current game date into the first unused row. Duplicate IDs are
 * allowed. Existing rows stay in place and a full table receives no write.
 */
void calendar_record_event_on_current_date(u8 id) {
    s16 i;
    for (i = 0; i < 121; i++) {
        DatedEntry *entry = (DatedEntry *)D_80197810[i];
        /* Writing ID 0xFF leaves the slot available to the next insertion. */
        if (entry->id == 0xFF) {
            entry->id = id;
            /* Leave +1 alone. Year occupies +2 and +3, followed by month and day. */
            entry->date = g_calendar_date[0];
            entry->date_02 = ((u8 *)g_calendar_date)[2];
            entry->date_03 = ((u8 *)g_calendar_date)[3];
            return;
        }
    }
}

/* === Packed event flags === */

/*
 * Write a nonnegative flag index. Exactly 1 sets the bit and every other value clears
 * it. The caller supplies a valid index.
 */
void event_flag_set(s32 flag, s32 value) {
    if (value == 1) {
        /* Eight flags per byte, low bit first. Flag 0x19 selects byte 3, mask 0x02. */
        g_event_flags[flag / 8] |= 1 << (flag % 8);
    } else {
        g_event_flags[flag / 8] &= ~(1 << (flag % 8));
    }
}

/*
 * Return the selected bit as 0 or 1. A negative flag asks for the inverse of the bit
 * at its magnitude. The magnitude must fit a signed halfword and index the table.
 */
int event_flag_test(s16 flag)
{
    s16 magnitude;
    int byte_index;
    int result;
    int was_negative;

    magnitude = flag;
    was_negative = 0;
    if (flag < 0) {
        magnitude = -flag;
        was_negative = 1;
    }

    /* The remainder after whole bytes gives the shift within g_event_flags. */
    byte_index = magnitude / 8;
    if ((((const u8 *)0x80193686)[byte_index] >> (magnitude - byte_index * 8)) & 1) {
        result = 1 - was_negative;
    } else {
        result = was_negative;
    }
    return result;
}

/* === Class comparison and scenario cleanup === */

/* Compare two class IDs, including the retail groups of equivalent IDs. */
u8 class_ids_are_equivalent(u8 primary_class_id, u8 secondary_class_id)
{
    /*
     * Return 1 for equal IDs or two members of the same group, otherwise 0. The
     * groups span 0x51 to 0x53, 0x54 to 0x55, 0x56 to 0x57, 0x5F to 0x60 and 0x63 to
     * 0x64.
     */
    if (primary_class_id == secondary_class_id) {
        return 1;
    }
    /* The byte subtraction wraps IDs below each base out of the accepted range. */
    if ((u8)(secondary_class_id - 0x51) < 3 && (u8)(primary_class_id - 0x51) < 3) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x54) < 2 && (u8)(primary_class_id - 0x54) < 2) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x56) < 2 && (u8)(primary_class_id - 0x56) < 2) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x5F) < 2 && (u8)(primary_class_id - 0x5F) < 2) {
        return 1;
    }
    if ((u8)(secondary_class_id - 0x63) < 2 && (u8)(primary_class_id - 0x63) < 2) {
        return 1;
    }
    return 0;
}

/* Clear transient character rows, special-slot values and related deployment entries. */
void army_clear_scenario_records(void) {
    s16 index;
    /* Preserve both endpoint rows, 0 and 99, in the scenario character table. */
    for (index = 1; index < 99; index++) {
        bzero(&g_scenario_character_records[index], sizeof(CharacterRecord));
    }
    /*
     * Clear all 120 soldier HP values. The pool's counts, maximum HP and status bytes
     * survive.
     */
    for (index = 0; index < 120; index++) {
        D_801953F4[index] = 0;
    }
    /* Squads 30 through 49 are cleared in full. The first 30 remain intact. */
    for (index = 30; index < 50; index++) {
        bzero(&g_squad_records[index], sizeof(SquadRecord));
    }
    /* Legions use flag 0x80 for this decision regardless of their index. */
    for (index = 0; index < 10; index++) {
        if (g_legion_records[index].flags & 0x80) {
            bzero(&g_legion_records[index], sizeof(LegionRecord));
        }
    }
}
