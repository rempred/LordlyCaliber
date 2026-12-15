/*
 * Battle turn resolution and command scheduling
 *
 * battle_build_command_stream walks the 20 actors in BattleSceneContext through successive
 * action passes. A BattleResolutionRecord holds up to three actors in a formation row. Each
 * turn updates the working roster and emits commands for playback. A 0x16 command describes
 * a group, 0x1F queues an individual strike result and 0x20 marks the group end.
 *
 * BattleCommandStream.word_00 is the current pass. The word at +0x828 sets a lower bound on
 * start times. Command 0x1C records an action spent, even on several paths that return
 * zero. Movement timing below is enabled when func_0020BFE4 reads 1 from D_800E9C12.
 * Durations use stream time units.
 *
 * To tune initiative, see the scoring rule for three actors and tie comparison in
 * battle_build_row_action_order. For combination frequency, see the squad unity test in
 * battle_try_resolve_combined_row_attack. For support strength, see the integer target
 * factor and divisor 12 in battle_schedule_legion_support_attack.
 *
 * Direct criticals double the amount in battle_actor_resolve_approach_attack, func_0022BFF8
 * and func_0022C78C. Failed damage rolls halve the packet amount before clamping it in
 * func_0022D14C, battle_try_resolve_combined_row_attack and func_00232458. These paths read
 * 16-byte rows from g_battle_action_table. BattleDispatchDescriptor keeps each target's hit
 * numerator, amount and extra result together.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/battle_art_lookup.h"
#include "game/battle_child_sprite.h"
#include "game/battle_clash.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_panel_record.h"
#include "game/battle_position_lookup.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_resolution_record.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/class_field_lookups.h"
#include "game/combat_evaluator.h"
#include "game/combat_selector.h"
#include "game/loader_scene.h"

typedef float f32;

/* === Roster and command stream views === */

struct BattleUnit;

/* Each retail copy transfers five 16-byte groups: the full 0x50 bytes. */
typedef struct { u32 words[20]; } LocalCopy;

/* Retail clears six words beside the 80-byte work copy. The sentinel walk
 * retains that layout; a bound on all runtime program lengths is not inferred. */
typedef struct {
    union {
        LocalCopy copy;
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } state;
    s32 buffer[6];
} LocalData;

/*
 * A packet holds up to ten target entries. The raw offsets and typed descriptor below refer
 * to the same 0x80 bytes.
 */
typedef union {
    BattleDispatchDescriptor descriptor;
    u8 bytes[128];
    u16 halves[64];
    s32 words[32];
} LocalPacket;

/*
 * Local view of a 0xF8-byte roster slot. The target at +0x68 can also encode a formation
 * position. The words at +0x84, +0x88 and +0x8C track lead time, active duration and the
 * path's return or remaining duration.
 */
typedef struct ResolutionObject {
    u8 *primary_children[3];
    u8 unknown0C[0x14];
    u16 hp;
    u8 unknown22[0x12];
    u8 alignment;
    u8 unknown35[0xB];
    u32 battle_flags;
    u8 unknown44[4];
    int primary_class_id;
    int secondary_class_id;
    u8 unknown50[4];
    int formation_column;
    int formation_row;
    int world_x;
    u8 unknown60[4];
    int world_z;
    int target_actor_index;
    int actions_used;
    int action_limit;
    u8 unknown74[4];
    u8 action_kind;
    u8 unknown79[3];
    u32 action_id;
    int field80;
    int field84;
    int field88;
    int field8C;
    int field90;
    int scheduled_time;
    u8 unknown98[0x60];
} ResolutionObject;

typedef struct ResolutionPointers { ResolutionObject *values[3]; } ResolutionPointers;

typedef struct StateBlock { int words[4]; } StateBlock;

typedef struct ResolutionRecord { u8 bytes[5]; } ResolutionRecord;

typedef struct InputRecord { u8 bytes[16]; } InputRecord;

/* This overlay retains the observed adjacent work/list storage. The evaluator
   clears six words but its terminated output has no established universal bound.
   The word view preserves writes into subsequent observed work fields. */
typedef union ResolutionTail {
    int words[50];
    struct {
        int evaluator[6];
        int selectedTimes[3];
        u8 unknown24[4];
        u8 mode;
        u8 unknown29[7];
        ResolutionPointers temporaryList;
        u8 unknown3C[4];
        int out0;
        int out1;
        int out2;
        int out3;
        u8 modifier;
        u8 unknown51[7];
        int selectedIds[4];
        int ids[12];
        int flags[12];
    } fields;
} ResolutionTail;

typedef struct ResolutionScratch {
    u8 raw[3];
    u8 unknown03[5];
    ResolutionPointers selectedList;
    u8 unknown14[4];
    ResolutionRecord records[3];
    u8 unknown27;
    ResolutionDescriptor descriptor;
    union {
        StateBlock blocks[5];
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } copiedState;
    ResolutionTail tail;
} ResolutionScratch;

/* Preserve the observed output/state adjacency, including evaluator writes
 * into the copied state. The 8-byte clear does not prove an output bound;
 * behavior beyond these 88 observed bytes remains a data-domain question. */
typedef union A9CWork {
    int words[22];
    struct {
        int output[2];
        union {
            StateBlock blocks[5];
            Func001F0E64Record record;
            Panel1F panel;
            Func001F197CState evaluator;
        } state;
    } fields;
} A9CWork;

/* The side routines keep their existing object interface. The copy
 * initializes the complete roster record held by this object. */
/* Observed byte/list offsets: A8, B0, B8 and E8; gap bytes are unconsumed. */
typedef struct DispatchLists {
    u8 modifier;
    u8 unknown01[7];
    int single[2];
    int ids[12];
    int flags[12];
} DispatchLists;

struct Opt1F;

/* Secondary class 0xA4 uses this counter modulo three in place of formation rank. */
extern u8 D_801CE8F8;
extern u8 D_801936E0;
extern u8 *D_801D073C;
extern InputRecord g_battle_action_table[];
extern const ResolutionPointers D_801F6C74;

static const u8 s_pad_801F68C4[12] = { 0 };
static const float D_801F68D0[13] = {
    0.0f, 0.6f, 0.8f, 1.0f, 1.3f, 1.6f, 2.0f,
    2.3f, 2.6f, 3.0f, 3.4f, 3.7f, 4.0f,
};
/* The ten accessed words span both existing original data owners. */
extern u8 D_801939CC;

void *battle_roster_lookup_actor(unsigned int actor_index);
void battle_command_insert_1_payload_word(s32 actor, s32 start_time, void *event_flags, s32 parameter);
void battle_command_insert_2_payload_words(s32 actor, s32 start_time, void *event_flags, s32 parameter, s32 value);
s32 battle_write_back_and_query_result_flags(void);
s32 battle_evaluate_playback_length(void *actor, s32 start_time, s32 *event_flags);
s32 battle_actor_matches_result_selector(struct BattleUnit *actor, unsigned int battle_flags);
s32 battle_actor_primary_class_is_135_136_or_161(void *);
s32 battle_actor_unit_size_is_two(void *);
s32 battle_count_soldiers_from_hp(s32, s32);
void battle_command_insert_actor_only(s32, s32, void *);
void battle_command_insert_3_payload_words(s32, s32, void *, s32, s32, s32);
s32 rand(void);
void battle_command_insert_4_payload_words(s32, s32, void *, s32, s32, s32, s32);
void battle_actor_increase_stat_modifier(void *record);
void battle_actor_decrease_stat_modifier(void *record);
void func_0021D7CC(void *record);
unsigned int func_00022e60(void);
s32 equipment_get_element(s32);
s32 battle_art_get_action_pose_selector(s32, s32, s32, s32);
s32 func_0020BFE4(void);
u16 battle_actor_find_weapon(void *);
s32 battle_roster_find_actor_index(void *);
int battle_compute_alignment_delta(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_physical_attack_power(BattleRosterRecord *, BattleRosterRecord *);
int battle_compute_evasion_power(BattleRosterRecord *);
int battle_compute_hit_chance(BattleRosterRecord *, BattleRosterRecord *, int, int);
int battle_find_triggered_class_change(BattleRosterRecord *, int);
s32 equipment_get_inflict_flags(s32);
s32 class_get_row_attack_id(s32, s32, s32);
s32 battle_attack_id_to_effect_id(u8);
u8 battle_effect_id_to_attack_id(u32);
s32 battle_formation_row_to_world_x(s32);
u8 battle_formation_row_to_rank(s32);
void battle_command_insert_6_payload_words(s32, s32, void *, s32, s32, s32, s32, s32, s32);
void battle_target_to_formation_pos(s32, s32 *, s32 *);
s32 attack_get_category(s32);
u8 attack_resolve_effective_category(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
s32 battle_actor_can_trigger_persuasion(void *);
int battle_effect_id_is_32_to_35_or_103(int);
int battle_roster_should_stop_actions(void);
int battle_choose_best_pattern_target(int, int, int, int);
u8 battle_resolve_combined_action_code(ResolutionRecord *, u32, u8 *);
int battle_count_legion_support_soldiers(int);
u8 class_get_front_row_attack_id(int, int);
void func_002101DC(void *, int, int, int (*)(const void *, const void *));
int battle_get_clash_flag_40(void);
void battle_command_insert_without_actor(int, int);
void battle_load_lookup_tables(void);
void battle_free_lookup_tables(void);
struct Opt1F *battle_get_enabled_attack_option(int);
int battle_get_clash_flag_08(void);
/* The getter produces a full zero-extended word, as declared by its existing callers. */
    extern int battle_get_session_flags(void);
int battle_roster_either_side_has_no_eligible_actors(void);
int battle_choose_legion_support_first_side(void);

int func_002331AC(const void *left_slot, const void *right_slot);

/* === Defeat and displacement === */
/*
 * Set the actor's HP to zero, clear status bits 1 through 5 and mark defeat. Starting at
 * start_time, schedule the selected response and retain the later of its end and the
 * actor's existing time. event_flags selects the special pair for secondary classes 45
 * through 48.
 */
void battle_actor_schedule_defeat(void *actor, s32 start_time, u8 event_flags)
{
    s32 battle_flags;
    s32 result;
    s32 actor_index;
    BattleRosterRecord *other_actor;
    s32 duration;
    s32 end_time;
    s32 first_end_time;
    battle_flags = ((BattleRosterRecord *)actor)->battle_flags & ~0x3E;
    ((BattleRosterRecord *)actor)->hp = 0;
    ((BattleRosterRecord *)actor)->battle_flags = battle_flags | 1;
    result = battle_write_back_and_query_result_flags();
    g_battle_scene_context->result_flags = result;
    actor_index = 0;
    /* A nonzero low half ends the available actions of every present, undefeated actor. */
    if ((u16)result != 0) {
        do {
            other_actor = battle_roster_lookup_actor(actor_index);
            result = battle_actor_is_absent_or_has_flag_0(other_actor);
            actor_index++;
            if (result == 0) {
                other_actor->actions_used = other_actor->action_limit;
            }
        } while (actor_index < 20);
        /* A matching result plays selector 0x24 in place of the usual two commands. */
        if (battle_actor_matches_result_selector(actor, g_battle_scene_context->result_flags) != 0) {
            battle_command_insert_2_payload_words(0x1D, start_time, actor, 0xFF, 0x24);
            first_end_time = start_time + battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)actor)->primary_children[0] + 0x44, 0x24, 0);
            if (((BattleRosterRecord *)actor)->scheduled_time < first_end_time) {
                ((BattleRosterRecord *)actor)->scheduled_time = first_end_time;
            }
            return;
        }
    }
    duration = battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)actor)->primary_children[0] + 0x44, 0x1D, 0);
    /* Only the combination of this class range and mask 0x10 selects 0x30 and 0x31. */
    if (battle_actor_secondary_class_is_45_to_48(actor) != 0 && (event_flags & 0x10)) {
        battle_command_insert_1_payload_word(0x30, start_time, actor, 0xFF);
        battle_command_insert_1_payload_word(0x31, start_time + duration, actor, 0xFF);
    } else {
        battle_command_insert_1_payload_word(0x13, start_time, actor, 0xFF);
        battle_command_insert_1_payload_word(0x14, start_time + duration, actor, 0xFF);
    }
    end_time = start_time + duration;
    if (((BattleRosterRecord *)actor)->scheduled_time < end_time) {
        ((BattleRosterRecord *)actor)->scheduled_time = end_time;
    }
}

/*
 * Move record one row back, adding one on side zero and subtracting one on side one. Move
 * world X and each present primary child by the same signed step of 38. Column, Z and
 * secondary children stay unchanged.
 */
static void battle_actor_shift_back_row(BattleRosterRecord *record)
{
    u32 index;
    s32 mode;
    void **cursor;
    ChildView *entry;

    mode = battle_actor_is_side_zero(record);
    index = 0;
    if (mode != 0) {
        record->formation_row += 1;
        record->world_x += 0x26;
        cursor = record->primary_children;
        do {
            entry = *cursor;
            index++;
            if (entry != 0) {
                entry->pos[0] += 0x26;
                entry = *cursor;
                /* Mirror the new child X as a signed halfword at +0x28. */
                *(s16 *)entry->field28 = entry->pos[0];
            }
            cursor++;
        } while (index < 3);
    } else {
        record->formation_row -= 1;
        record->world_x -= 0x26;
        cursor = record->primary_children;
        do {
            entry = *cursor;
            index++;
            if (entry != 0) {
                entry->pos[0] -= 0x26;
                entry = *cursor;
                *(s16 *)entry->field28 = entry->pos[0];
            }
            cursor++;
        } while (index < 3);
    }
}

/*
 * Return one if actor can shift a row. Reject primary classes 135, 136 and 161, a nonzero
 * byte D_801936E0, the rear edge or an occupied destination. Two rows back, check the
 * same and both adjacent columns for conflicts involving size two.
 */
static s32 battle_actor_can_shift_back_row(BattleRosterRecord *actor)
{
    s32 row;
    s32 result;
    void *entry;

    result = 1;
    if (battle_actor_primary_class_is_135_136_or_161(actor) != 0) {
        return 0;
    }
    if (D_801936E0 != 0) {
        return 0;
    }
    if (battle_actor_is_side_zero(actor) != 0) {
        row = actor->formation_row;
        if (row == 8 || !battle_actor_is_absent_or_has_flag_0(
                battle_roster_find_actor_at_position(actor->formation_column, row + 1))) {
            result = 0;
        } else if (battle_actor_unit_size_is_two(actor) != 0) {
            /* A size two mover needs all three positions clear of active actors. */
            result = battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column,
                actor->formation_row + 2)) != 0;
            if (battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column + 1,
                actor->formation_row + 2)) == 0) {
                result = 0;
            }
            if (battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column - 1,
                actor->formation_row + 2)) == 0) {
                result = 0;
            }
        } else {
            /* For any other mover, only a size two occupant blocks at this distance. */
            entry = battle_roster_find_actor_at_position(actor->formation_column, actor->formation_row + 2);
            if (battle_actor_is_absent_or_has_flag_0(entry) == 0) {
                result = battle_actor_unit_size_is_two(entry) == 0;
            }
            entry = battle_roster_find_actor_at_position(actor->formation_column + 1, actor->formation_row + 2);
            if (battle_actor_is_absent_or_has_flag_0(entry) == 0) {
                result &= -(battle_actor_unit_size_is_two(entry) == 0);
            }
            /* Both directions finish the remaining column at the same distance. */
            entry = battle_roster_find_actor_at_position(actor->formation_column - 1, actor->formation_row + 2);
            if (battle_actor_is_absent_or_has_flag_0(entry) == 0) {
                result &= -(battle_actor_unit_size_is_two(entry) == 0);
            }
        }
    } else {
        /* Mirror the same tests toward row zero on the opposite side. */
        row = actor->formation_row;
        if (row == 0 || !battle_actor_is_absent_or_has_flag_0(
                battle_roster_find_actor_at_position(actor->formation_column, row - 1))) {
            result = 0;
        } else if (battle_actor_unit_size_is_two(actor) != 0) {
            result = battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column,
                actor->formation_row - 2)) != 0;
            if (battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column + 1,
                actor->formation_row - 2)) == 0) {
                result = 0;
            }
            if (battle_actor_is_absent_or_has_flag_0(battle_roster_find_actor_at_position(actor->formation_column - 1,
                actor->formation_row - 2)) == 0) {
                result = 0;
            }
        } else {
            entry = battle_roster_find_actor_at_position(actor->formation_column, actor->formation_row - 2);
            if (battle_actor_is_absent_or_has_flag_0(entry) == 0) {
                result = battle_actor_unit_size_is_two(entry) == 0;
            }
            entry = battle_roster_find_actor_at_position(actor->formation_column + 1, actor->formation_row - 2);
            if (battle_actor_is_absent_or_has_flag_0(entry) == 0) {
                result &= -(battle_actor_unit_size_is_two(entry) == 0);
            }
            entry = battle_roster_find_actor_at_position(actor->formation_column - 1, actor->formation_row - 2);
            if (battle_actor_is_absent_or_has_flag_0(entry) == 0) {
                result &= -(battle_actor_unit_size_is_two(entry) == 0);
            }
        }
    }
    return result;
}

/* === HP changes and status effects === */
/*
 * Apply packet amount to record and assign field94 as its scheduled time. On survival,
 * adjust requests a row shift. Lethal damage clears status bits and sets defeat. unused1
 * and unused4 have no effect.
 */
static void func_0022A7B8(void *record, s32 unused1, s32 field94, s32 amount, s32 unused4, s32 adjust)
{
    s32 result;
    s32 first;
    s32 second;
    s32 mask;
    s32 clear_index;
    s32 remaining;
    s32 updated;
    BattleRosterRecord *entry;
    if (battle_actor_secondary_class_is_one(record) != 0) {
        remaining = ((BattleRosterRecord *)record)->hp;
        if (amount >= remaining) {
            /*
             * Secondary class 1 loses both sets of three child pointers and skips the
             * result query below.
             */
            clear_index = 0;
            do {
                ((BattleRosterRecord *)record)->primary_children[clear_index] = 0;
                ((BattleRosterRecord *)record)->secondary_children[clear_index] = 0;
                clear_index++;
            } while (clear_index < 3);
            ((BattleRosterRecord *)record)->hp = 0;
            ((BattleRosterRecord *)record)->scheduled_time = field94;
            ((BattleRosterRecord *)record)->battle_flags = (((BattleRosterRecord *)record)->battle_flags & ~0x3E) | 1;
            return;
        }
        /*
         * Both counts use HP after subtraction. With stable inputs they agree, so this
         * branch removes no children on a surviving packet hit.
         */
        /* Retail calls twice and reloads both fields between the calls. */
        first = battle_count_soldiers_from_hp(remaining - amount, ((BattleRosterRecord *)record)->max_hp);
        second = battle_count_soldiers_from_hp(((BattleRosterRecord *)record)->hp - amount, ((BattleRosterRecord *)record)->max_hp);
        if (second != first) {
            mask = ((1 << second) - 1) ^ ((1 << first) - 1);
            for (remaining = 0; (u32)remaining < 3; ++remaining) {
                if ((mask >> remaining) & 1) {
                    ((BattleRosterRecord *)record)->primary_children[remaining] = 0;
                    ((BattleRosterRecord *)record)->secondary_children[remaining] = 0;
                }
            }
        }
        updated = ((BattleRosterRecord *)record)->hp - amount;
        ((BattleRosterRecord *)record)->hp = updated;
        if (adjust != 0) {
            battle_actor_shift_back_row(record);
        }
        ((BattleRosterRecord *)record)->scheduled_time = field94;
        return;
    }
    mask = ((BattleRosterRecord *)record)->hp;
    if (amount < mask) {
        updated = mask - amount;
        ((BattleRosterRecord *)record)->hp = updated;
        if (adjust != 0) {
            battle_actor_shift_back_row(record);
        }
        ((BattleRosterRecord *)record)->scheduled_time = field94;
        return;
    }
    ((BattleRosterRecord *)record)->hp = 0;
    ((BattleRosterRecord *)record)->scheduled_time = field94;
    ((BattleRosterRecord *)record)->battle_flags = (((BattleRosterRecord *)record)->battle_flags & ~0x3E) | 1;
    result = battle_write_back_and_query_result_flags();
    g_battle_scene_context->result_flags = result;
    first = 0;
    if ((u16)result) {
        do {
            entry = battle_roster_lookup_actor(first);
            result = battle_actor_is_absent_or_has_flag_0(entry);
            first++;
            if (result == 0) {
                entry->actions_used = entry->action_limit;
            }
        } while (first < 20);
    }
}

/*
 * Schedule a survivor's response from initial_time and extend the record's end time.
 * Nonzero mode enables a luck check before applying incoming weapon flags. The 0x1A command
 * also uses parameter.
 */
static void func_0022A964(void *record, s32 initial_time, s32 mode, s32 parameter, u8 flags) {
    s32 event_code;
    u32 sample0;
    u32 sample1;
    s32 next_time;
    s32 scan_result;
    s32 index;
    s32 time;
    s32 mode_bits;
    s32 scan_mask;
    u32 field30;
    BattleRosterRecord *entry;

    time = initial_time;
    if (battle_actor_has_flag_1(record) == 0) {
        event_code = 0x12;
        if (mode != 0) {
            event_code = 0xD;
        }
        battle_command_insert_1_payload_word(event_code, time, record, 0xFF);
        /*
         * Mode zero uses selector 0x1A after command 0x12. Other modes use selector 0x12
         * after 0x0D.
         */
        time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44,
            ((0 - (mode == 0)) & 0x1A) | 0x12, 0);
    } else {
        battle_command_insert_actor_only(0x2C, time, record);
    }
    if (mode != 0) {
        if (battle_actor_has_flag_2(record) != 0) {
            if (battle_actor_has_flag_3(record) == 0) {
                if (battle_actor_has_flag_1(record) == 0) {
                    /*
                     * A roll equal to luck clears actor bit 2. Even luck zero succeeds on
                     * residue zero.
                     */
                    field30 = ((BattleRosterRecord *)record)->luck;
                    sample0 = rand();
                    sample1 = rand();
                    if (field30 >= (u32) ((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100)) {
                        battle_command_insert_1_payload_word(0x26, time, record, 0xFF);
                        ((BattleRosterRecord *)record)->battle_flags = (((BattleRosterRecord *)record)->battle_flags & ~4);
                        time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x23, 0);
                        if (battle_actor_has_flag_4(record) != 0) {
                            battle_command_insert_1_payload_word(0x27, time, record, 0xFF);
                        }
                    }
                }
            }
        }
    }
    /*
     * Test weapon masks 8, 4 and 2 in order. A blocked choice resumes the current status
     * pose without trying a lower priority mask.
     */
    mode_bits = flags & 0xE;
    if (mode_bits != 0) {
        if (flags & 8) {
            if (battle_actor_has_flag_1(record) == 0) {
                battle_command_insert_1_payload_word(0x23, time, record, 0xFF);
                time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x26, 0);
                /*
                 * Add 22 after selector 0x26. Mask 8 replaces actor bits 2 through 4 with
                 * bit 1 and prompts a result query.
                 */
                time += 0x16;
                battle_command_insert_actor_only(0x2C, time, record);
                ((BattleRosterRecord *)record)->battle_flags = ((((BattleRosterRecord *)record)->battle_flags & ~0x1C) | 2);
                if (((BattleRosterRecord *)record)->scheduled_time < time) {
                    ((BattleRosterRecord *)record)->scheduled_time = time;
                }
                scan_mask = battle_write_back_and_query_result_flags();
                g_battle_scene_context->result_flags = scan_mask;
                if (scan_mask & 0xFFFF) {
                    index = 0;
                    do {
                        entry = battle_roster_lookup_actor(index);
                        scan_result = battle_actor_is_absent_or_has_flag_0(entry);
                        index += 1;
                        if (scan_result == 0) {
                            entry->actions_used = entry->action_limit;
                        }
                    } while (index < 0x14);
                    if (battle_actor_matches_result_selector(record, g_battle_scene_context->result_flags) != 0) {
                        battle_command_insert_2_payload_words(0x1D, time, record, 0xFF, 0x24);
                        next_time = time + battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x24, 0);
                        if (((BattleRosterRecord *)record)->scheduled_time < next_time) {
                            ((BattleRosterRecord *)record)->scheduled_time = next_time;
                        }
                    }
                }
                return;
            }
        } else if (flags & 4) {
            if ((battle_actor_has_flag_1(record) == 0) && (battle_actor_has_flag_3(record) == 0)) {
                /*
                 * Mask 4 sets actor bit 3. Only the low bytes of time + 100 and parameter
                 * reach the stream.
                 */
                battle_command_insert_3_payload_words(0x1A, time, record, 0xFF, time + 0x64, parameter & 0xFF);
                time = time + battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x20, 0);
                ((BattleRosterRecord *)record)->battle_flags = ((((BattleRosterRecord *)record)->battle_flags & ~0x14) | 8);
                if (((BattleRosterRecord *)record)->scheduled_time < time) {
                    ((BattleRosterRecord *)record)->scheduled_time = time;
                }
                return;
            }
        } else if ((flags & 2) && (battle_actor_has_flag_1(record) == 0) && (battle_actor_has_flag_3(record) == 0) &&
            (battle_actor_has_flag_2(record) == 0)) {
            /* Mask 2 needs bits 1 through 3 clear and replaces actor bit 4 with bit 2. */
            battle_command_insert_1_payload_word(0x25, time, record, 0xFF);
            time = time + battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x22, 0);
            ((BattleRosterRecord *)record)->battle_flags = ((((BattleRosterRecord *)record)->battle_flags & ~0x10) | 4);
            if (((BattleRosterRecord *)record)->scheduled_time < time) {
                ((BattleRosterRecord *)record)->scheduled_time = time;
            }
            return;
        }
    }
    if (battle_actor_has_flag_1(record) == 0) {
        if (battle_actor_has_flag_3(record) != 0) {
            battle_command_insert_2_payload_words(0x1D, time, record, 0xFF, 0x20);
            time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x20, 0);
        } else if (battle_actor_has_flag_2(record) != 0) {
            battle_command_insert_2_payload_words(0x1D, time, record, 0xFF, 0x22);
            time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x22, 0);
        }
    }
    if (((BattleRosterRecord *)record)->scheduled_time < time) {
        ((BattleRosterRecord *)record)->scheduled_time = time;
    }
}

/*
 * Encode amount high byte first at time, then update HP and schedule the reaction. With bit
 * 1 clear, add offset to the duration of selector 0x11 for nonzero mode or 0x19 for zero
 * mode. Forward parameter and flags to the survivor path or flags to defeat.
 */
static void battle_actor_schedule_damage(void *record, s32 offset, s32 time, s32 amount, s32 parameter, u8 flags,
    s32 mode, s32 adjust) {
    s32 changed_bits;
    s32 surviving_count;
    s32 original_count;
    s32 next_time;
    s32 delta;
    u16 soldier_hp;
    u16 current_hp;
    u32 index;

    if (battle_actor_has_flag_1(record) == 0) {
        delta = battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44,
            mode ? 0x11 : 0x19, 0) + offset;
        if (mode != 0) {
            if (adjust != 0) {
                battle_command_insert_4_payload_words(0x32, time, record, 0xFF, amount >> 8, amount & 0xFF, parameter);
                battle_actor_shift_back_row(record);
            } else {
                battle_command_insert_4_payload_words(0xC, time, record, 0xFF, amount >> 8, amount & 0xFF, parameter);
            }
        } else {
            /* Mode zero with bit 1 clear bypasses the adjustment even if requested. */
            battle_command_insert_4_payload_words(0x10, time, record, 0xFF, amount >> 8, amount & 0xFF, parameter);
        }
    } else {
        /* Actor bit 1 fixes the delay at six regardless of mode and offset. */
        delta = 6;
        if (adjust != 0) {
            /* Apply the shift before testing whether the hit is lethal. */
            battle_command_insert_4_payload_words(0x32, time, record, 0xFF, amount >> 8, amount & 0xFF, parameter);
            battle_actor_shift_back_row(record);
        } else {
            battle_command_insert_4_payload_words(0xC, time, record, 0xFF, amount >> 8, amount & 0xFF, parameter);
        }
    }

    do {
        if (battle_actor_secondary_class_is_one(record) != 0) {
            soldier_hp = ((BattleRosterRecord *)record)->hp;
            if (amount >= (s32)soldier_hp) {
                break;
            }
            /*
             * For max HP of at least three, each complete group spans max_hp / 3 rounded down.
             * Count a partial group too and cap the count at three.
             */
            surviving_count = battle_count_soldiers_from_hp(soldier_hp - amount, ((BattleRosterRecord *)record)->max_hp);
            original_count = battle_count_soldiers_from_hp(((BattleRosterRecord *)record)->hp, ((BattleRosterRecord *)record)->max_hp);
            ((BattleRosterRecord *)record)->hp -= amount;
            if (original_count != surviving_count) {
                /*
                 * XOR the masks before and after damage. Going from three groups to one selects
                 * children 1 and 2 with mask 0x06.
                 */
                changed_bits = ((1 << original_count) - 1) ^ ((1 << surviving_count) - 1);
                battle_command_insert_1_payload_word(0x13, time + delta, record, changed_bits);
                delta += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x1D, 0);
                battle_command_insert_1_payload_word(0x15, time + delta, record, changed_bits);
                for (index = 0; index < 3; ++index) {
                    if ((changed_bits >> index) & 1) {
                        /* Clear matching primary and secondary pointers, 0x0C bytes apart. */
                        ((BattleRosterRecord *)record)->primary_children[index] = 0;
                        ((BattleRosterRecord *)record)->secondary_children[index] = 0;
                    }
                }
                next_time = time + delta;
                if (((BattleRosterRecord *)record)->scheduled_time < next_time) {
                    ((BattleRosterRecord *)record)->scheduled_time = next_time;
                }
            }
            if (surviving_count != 0) {
                parameter &= 0xFF;
                time += delta;
                func_0022A964(record, time, mode, parameter, flags);
            }
            return;
        }
        current_hp = ((BattleRosterRecord *)record)->hp;
        if (amount < (s32)current_hp) {
            ((BattleRosterRecord *)record)->hp = current_hp - amount;
            time += delta;
            func_0022A964(record, time, mode, parameter & 0xFF, flags);
            return;
        }
    } while (0);
    /* Damage equal to current HP also reaches defeat. */
    time += delta;
    battle_actor_schedule_defeat(record, time, flags);
}

/*
 * Apply the packet effect in *state to record, writing zero back on rejection. Code 7 alone
 * can pass the initial defeat check. Unhandled codes otherwise survive unchanged.
 */
static void func_0022B06C(void *record, u8 *state)
{
    s32 result;
    s32 index;
    s32 flags;
    if (battle_actor_is_absent_or_has_flag_0(record) != 0 && *state != 7) {
        *state = 0;
        return;
    }
    switch (*state) {
    case 3:
        if (battle_actor_has_flag_1(record) != 0) {
            *state = 0;
            break;
        }
        /*
         * Code 3 sets bit 1 and can exhaust the entire roster's actions through the result
         * query.
         */
        ((BattleRosterRecord *)record)->battle_flags |= 2;
        result = battle_write_back_and_query_result_flags();
        g_battle_scene_context->result_flags = result;
        index = 0;
        if ((u16)result != 0) {
            for (;;) {
                record = battle_roster_lookup_actor(index);
                result = battle_actor_is_absent_or_has_flag_0(record);
                index++;
                if (result == 0) {
                    ((BattleRosterRecord *)record)->actions_used = ((BattleRosterRecord *)record)->action_limit;
                }
                if (index >= 20) {
                    break;
                }
            }
        }
        break;
    case 8:
        /* Code 8 rejects masks 0x02 and 0x08. Code 4 also rejects 0x04. */
        flags = ((BattleRosterRecord *)record)->battle_flags;
        if (flags & 0xA) {
            *state = 0;
            break;
        }
        ((BattleRosterRecord *)record)->battle_flags = flags | 8;
        break;
    case 4:
        flags = ((BattleRosterRecord *)record)->battle_flags;
        if (flags & 0xE) {
            *state = 0;
            break;
        }
        ((BattleRosterRecord *)record)->battle_flags = flags | 4;
        break;
    case 10:
        /* Code 10 applies the stat penalty only when bits 1 through 4 are all clear. */
        flags = ((BattleRosterRecord *)record)->battle_flags;
        if (flags & 0x1E) {
            *state = 0;
            break;
        }
        result = flags | 0x10;
        ((BattleRosterRecord *)record)->battle_flags = result;
        func_0021D7CC(record);
        break;
    case 5:
        /* Codes 5 and 6 adjust the accumulated stat rate by plus or minus 0.1f. */
        battle_actor_increase_stat_modifier(record);
        break;
    case 6:
        battle_actor_decrease_stat_modifier(record);
        break;
    case 11:
        flags = ((BattleRosterRecord *)record)->battle_flags;
        if (!(flags & 0x3E)) {
            *state = 0;
            break;
        }
        result = flags & ~0x3E;
        /*
         * Adding mask 0x10 and clearing mask 0x3E both recalculate without changing the
         * accumulated rate.
         */
        ((BattleRosterRecord *)record)->battle_flags = result;
        func_0021D7CC(record);
        break;
    case 7:
        if (battle_actor_secondary_class_is_45_to_48(record) != 0) {
            break;
        }
        /* Otherwise share the state reset with case 2. */
    case 2:
        *state = 0;
        break;
    }
}

/* === Direct attacks === */
/*
 * Choose a target starting with the front row and spend one action. A missing target
 * returns zero after spending the turn. Otherwise return one, even for a miss or an action
 * without a damage check. Read the requested time from *outWord and write the next
 * scheduling time there.
 */
s32 battle_actor_resolve_approach_attack(BattleRosterRecord *source, s32 *outWord)
{
    LocalData data;
    u32 action_byte;
    s32 *last;
    s32 missMask;
    u32 early_bound, default_bound, loaded;
    s32 entry_count;
    s32 anim_duration;
    s32 return_duration;
    s32 window_start;
    s32 window_end;
    u8 weapon_element;
    u8 target_col;
    u8 target_row;
    u8 secondary_class_change;
    s32 is_critical;
    s32 damage_amount;
    u8 *hit_scan_ptr;
    s32 art_mode;
    s32 miss_fx_id;
    BattleRosterRecord *target_actor;
    s32 target_sched_time;
    s32 min_start_time;
    s32 weapon_id;
    s32 evade_end_time;
    s32 idle_art_id;
    s32 attacker_accuracy;
    u32 rand_hi;
    s32 special_start_time;
    s32 last_hit_time;
    s32 multi_accuracy;
    s32 action_base_time;
    s32 miss_base_time;
    s32 evade_recover_time;
    s32 step_anim_time;
    u32 rand_mid;
    s32 can_guard;
    s32 start_time;
    s32 hit_react_duration;
    s32 attack_begin_time;
    u8 *child_record_ptr;
    u8 *move_child_ptr;
    s32 target_index;
    s32 attack_art_id;
    s32 eval_duration;
    u8 *target_child_ptr;
    s32 recovery_delta;
    s32 hit_offset;
    s32 status_end_time;
    s32 target_end_time;
    s32 active_window;
    s32 next_out_time;
    s32 fx_end_time;
    s32 recover_anim_id;
    /* The three-record walk and buffer walk reuse this real index. */
    s32 index;
    s32 multi_hit_count;
    s32 approach_time;
    s32 result_flag;
    s32 sched_time;
    s32 early_sched_time;
    s32 actions_used;
    s32 fx_duration;
    s32 idle_sched_time;
    s32 crit_bonus;
    u32 multi_hit_chance;
    u32 hit_flag;
    u32 clamped_attack_time;
    u32 clamped_early_time;
    u32 clamped_idle_time;
    u8 action_category;
    u32 alignment_delta;

    secondary_class_change = 0;
    /* A zero category bypasses the hit and damage checks. */
    action_category = g_battle_action_table[source->action_id].bytes[2];
    bzero(&data.buffer[0], 0x18);
    approach_time = 0;
    /* Zero before use, after buffer/offset initialization. This order retains
     * the original entry stores under the pinned compiler. */
    return_duration = 0;
    target_index = battle_select_front_row_first_target_index(source);
    ((ResolutionObject *)source)->target_actor_index = target_index;
    if (target_index < 0) {
        early_sched_time = source->scheduled_time;
        min_start_time = *outWord;
        if (early_sched_time < min_start_time) {
            early_sched_time = min_start_time;
        }
        early_bound = (u32)g_battle_command_stream;
        source->scheduled_time = early_sched_time;
        /*
         * The word at stream +0x828 is an unsigned lower bound shared across action groups.
         */
        early_bound = *(u32 *)&((BattleCommandStream *)early_bound)->field_825[3];
        if (early_bound < (u32)early_sched_time) {
            clamped_early_time = (u32)early_sched_time;
        } else {
            clamped_early_time = early_bound;
        }
        source->scheduled_time = (s32)clamped_early_time;
        battle_command_insert_actor_only(0x1C, (s32)clamped_early_time, source);
        actions_used = source->actions_used;
        next_out_time = source->scheduled_time;
        actions_used += 1;
        source->actions_used = actions_used;
        *outWord = next_out_time;
        return 0;
    } else if (action_category == 0) {
        start_time = *outWord;
        idle_sched_time = source->scheduled_time;
        /* The sign mask replaces a negative requested start with zero. */
        start_time = start_time & ((s32)~start_time >> 0x1F);
        if (start_time < idle_sched_time) {
            start_time = idle_sched_time;
        }
        if (idle_sched_time < start_time) {
            idle_sched_time = start_time;
        }
        default_bound = (u32)g_battle_command_stream;
        source->scheduled_time = idle_sched_time;
        default_bound = *(u32 *)&((BattleCommandStream *)default_bound)->field_825[3];
        if (default_bound < (u32)idle_sched_time) {
            clamped_idle_time = (u32)idle_sched_time;
        } else {
            clamped_idle_time = default_bound;
        }
        source->scheduled_time = (s32)clamped_idle_time;
        battle_command_insert_actor_only(0x1C, (s32)clamped_idle_time, source);
        start_time = source->scheduled_time;
        source->actions_used++;
        if (func_0020BFE4() != 0) {
            child_record_ptr = source->primary_children[0];
            data.state.copy = *(LocalCopy *)(child_record_ptr + 0x44);
            idle_art_id = battle_art_get_action_pose_selector(source->primary_class_id.word, source->secondary_class_id.word,
                (s32)source->action_id, 0) & 0xFF;
            func_001F0E64(&data.state.record, idle_art_id);
            anim_duration = func_001F197C(source, &data.state.evaluator, 0);
            battle_command_insert_2_payload_words(0x1D, start_time, source, 0xFF, idle_art_id);
        } else {
            /* With movement off, this branch lasts ten units and queues 0x36. */
            anim_duration = 0xA;
        }
        if (func_0020BFE4() == 0) {
            battle_command_insert_3_payload_words(0x36, start_time, source, 0xE, 0, (s32)source->action_id);
        }
        ((ResolutionObject *)source)->field88 = anim_duration;
        ((ResolutionObject *)source)->field84 = 0;
        ((ResolutionObject *)source)->field8C = 0;
        source->scheduled_time = (s32)(start_time + anim_duration);
        next_out_time = start_time + ((ResolutionObject *)source)->field88;
        *outWord = next_out_time;
        return 1;
    } else {
        target_actor = battle_roster_lookup_actor(target_index);
        /* Save the original formation for the return trip before a possible row shift. */
        target_col = ((u8 *)&target_actor->formation_column)[3];
        target_row = ((u8 *)&target_actor->formation_row)[3];
        if (func_0020BFE4() != 0) {
            approach_time = battle_actor_compute_target_approach_time(source, target_actor, (s32)source->world_x, (s32)source->world_z);
            /* Classes 71 and 72 subtract 15 now and add five after command 0x22. */
            if (battle_actor_secondary_class_is_71_or_72(source) != 0) {
                approach_time -= 0xF;
            }
        }
        sched_time = source->scheduled_time;
        /*
         * Start no earlier than zero or the source's time. Arrival must reach both the
         * requested time and the target's time before the stream bound is applied.
         */
        start_time = *outWord - approach_time;
        start_time = start_time & ((s32)~start_time >> 0x1F);
        if (start_time < sched_time) {
            start_time = sched_time;
        }
        target_sched_time = target_actor->scheduled_time;
        if ((start_time + approach_time) < target_sched_time) {
            start_time = target_sched_time - approach_time;
        }
        if (sched_time < start_time) {
            sched_time = start_time;
        }
        loaded = (u32)g_battle_command_stream;
        source->scheduled_time = sched_time;
        loaded = *(u32 *)&((BattleCommandStream *)loaded)->field_825[3];
        if (loaded < (u32)sched_time) {
            clamped_attack_time = (u32)sched_time;
        } else {
            clamped_attack_time = loaded;
        }
        source->scheduled_time = (s32)clamped_attack_time;
        battle_command_insert_actor_only(0x1C, (s32)clamped_attack_time, source);
        start_time = source->scheduled_time;
        source->actions_used++;
        if (func_0020BFE4() != 0) {
            if (battle_actor_secondary_class_is_one(source) != 0) {
                battle_command_insert_3_payload_words(3, start_time, source, 0xFF, ((ResolutionObject *)source)->target_actor_index, 5);
            } else {
                battle_command_insert_3_payload_words(2, start_time, source, 0xFF, ((ResolutionObject *)source)->target_actor_index, 5);
            }
            /* Movement types other than 1 append selector 6 to travel time. */
            if (class_get_movement_type(source->primary_class_id.bytes.low,
                                        source->secondary_class_id.bytes.low) != 1) {
                move_child_ptr = source->primary_children[0];
                data.state.copy = *(LocalCopy *)(move_child_ptr + 0x44);
                func_001F0E64(&data.state.record, 6);
                step_anim_time = func_001F197C(source, &data.state.evaluator, 0);
                battle_command_insert_2_payload_words(5, start_time + approach_time, source, 0xFF, 6);
                approach_time += step_anim_time;
            }
        }
        attacker_accuracy = battle_compute_accuracy_power(source);
        hit_flag = battle_compute_hit_chance(source, target_actor, attacker_accuracy,
            battle_compute_evasion_power(target_actor));
        /*
         * Combine three draws before reducing modulo 100. Equality with the hit threshold
         * misses.
         */
        rand_hi = rand();
        rand_mid = rand();
        hit_flag = (u32)((((rand_hi << 0x12) & 0x0C000000) | (rand_mid << 0xF) | rand()) % 100) < hit_flag;
        data.state.copy = *(LocalCopy *)((u8 *)source->primary_children[0] + 0x44);
        art_mode = 0;
        if (hit_flag == 0) {
            if (battle_art_get_class_response_byte(target_actor->primary_class_id.word, target_actor->secondary_class_id.word) & 0xFF) {
                art_mode = 2;
            } else {
                art_mode = 1;
            }
        }
        attack_art_id = battle_art_get_action_pose_selector(source->primary_class_id.word, source->secondary_class_id.word,
            (s32)source->action_id, art_mode);
        func_001F0E64(&data.state.record, attack_art_id & 0xFF);
        eval_duration = func_001F197C(source, &data.state.evaluator, &data.buffer[0]);
        /* Count every nonnegative marker before the evaluator's -1 terminator. */
        entry_count = 0;
        anim_duration = eval_duration;
        if (data.buffer[0] >= 0) {
            hit_scan_ptr = (u8 *)&data;
            do {
                hit_scan_ptr += 4;
                entry_count += 1;
            } while ((*(s32 *)((s8 *)(hit_scan_ptr) + (0x50))) >= 0);
        }
        if (func_0020BFE4() != 0) {
            if (battle_actor_secondary_class_is_71_or_72(source) != 0) {
                battle_command_insert_actor_only(0x22, start_time + approach_time, source);
                approach_time += 5;
                special_start_time = start_time + approach_time;
                battle_command_insert_3_payload_words(0x21, special_start_time, source, 0xFF, attack_art_id & 0xFF,
                    ((ResolutionObject *)source)->target_actor_index);
                battle_command_insert_2_payload_words(5, special_start_time + data.buffer[0], source, 0xFF, 0xFF);
            } else {
                if (hit_flag != 0) {
                    battle_command_insert_3_payload_words(6, start_time + approach_time, source, 0xFF, attack_art_id & 0xFF,
                        (s32)source->action_id);
                } else {
                    battle_command_insert_3_payload_words(7, start_time + approach_time, source, 0xFF, attack_art_id & 0xFF,
                        (s32)source->action_id);
                }
            }
        } else {
            if (hit_flag != 0) {
                battle_command_insert_3_payload_words(6, start_time + approach_time, source, 0, 0, (s32)source->action_id);
            } else {
                battle_command_insert_3_payload_words(7, start_time + approach_time, source, 0, 0, (s32)source->action_id);
            }
            /*
             * Override only marker zero and the duration. A later last marker still
             * determines contact.
             */
            anim_duration = 0xF;
            data.buffer[0] = 0xA;
        }
        attack_begin_time = start_time + approach_time;
        window_start = attack_begin_time;
        window_end = attack_begin_time + anim_duration;
        weapon_id = battle_actor_find_weapon(source) & 0xFFFF;
        if (weapon_id != 0) {
            weapon_element = equipment_get_element(weapon_id);
        } else {
            weapon_element = 0;
        }
        /*
         * On a hit, only the last marker applies damage. Earlier markers schedule
         * reactions.
         */
        last_hit_time = start_time + approach_time + data.buffer[entry_count - 1];
        if (hit_flag != 0) {
            battle_command_insert_1_payload_word(0x3E, last_hit_time, source, weapon_element);
            if (func_0020BFE4() != 0) {
                battle_command_insert_4_payload_words(0x17, last_hit_time, 0, 0x5D, (s32)weapon_element,
                    battle_roster_find_actor_index(source), ((ResolutionObject *)source)->target_actor_index);
            }
            if (last_hit_time < window_start) {
                window_start = last_hit_time;
            }
            /* Extend the window through 25 units of hit effect or five with movement off. */
            if (func_0020BFE4() != 0) {
                fx_duration = 0x19;
            } else {
                fx_duration = 5;
            }
            fx_end_time = fx_duration + last_hit_time;
            if (window_end < fx_end_time) {
                window_end = fx_end_time;
            }
        } else if (battle_art_get_class_response_byte(target_actor->primary_class_id.word, target_actor->secondary_class_id.word) & 0xFF) {
            if (battle_actor_is_side_one(target_actor) != 0) {
                miss_fx_id = 0x60;
            } else {
                miss_fx_id = 0x5F;
            }
            if (func_0020BFE4() != 0) {
                battle_command_insert_4_payload_words(0x17, last_hit_time, 0, miss_fx_id, (s32)weapon_element,
                    battle_roster_find_actor_index(source), ((ResolutionObject *)source)->target_actor_index);
            }
            if (last_hit_time < window_start) {
                window_start = last_hit_time;
            }
            /*
             * The response window lasts 15 or five units because 0x0F already includes bit
             * mask 5.
             */
            missMask = 0xF;
            if (func_0020BFE4() == 0) missMask = 0;
            missMask |= 5;
            fx_end_time = last_hit_time + missMask;
            if (window_end < fx_end_time) {
                window_end = fx_end_time;
            }
        }
        multi_hit_count = 0;
        if (hit_flag != 0) {
            /*
             * The critical threshold is (source luck minus target luck) / 2 + 5. A positive
             * threshold needs rand() % 100 below it. Child hit rolls are separate.
             */
            is_critical = battle_actor_roll_luck_advantage(source, target_actor);
            if (battle_actor_secondary_class_is_one(source) != 0) {
                index = 0;
                do {
                    if (source->primary_children[index] != 0) {
                        multi_accuracy = battle_compute_accuracy_power(source);
                        multi_hit_chance = battle_compute_hit_chance(source, target_actor, multi_accuracy,
                            battle_compute_evasion_power(target_actor));
                        multi_hit_count += ((s32)func_00022e60() % 100) < (s32)multi_hit_chance;
                    }
                    index += 1;
                } while ((u32)index < 3U);
                /*
                 * Truncate physical power times D_801F68D0[successful children] before
                 * computing damage. Even zero successes indexes the table.
                 */
                damage_amount = battle_compute_attack_amount(source, target_actor,
                    (f32)(s32)((f32)battle_compute_physical_attack_power(source,
                    target_actor) * D_801F68D0[multi_hit_count]), 0, 0, 0);
            } else {
                damage_amount = battle_resolve_single_attack_amount(source, target_actor, 0, 0, 0);
            }
            hit_react_duration = battle_evaluate_playback_length((u8 *)target_actor->primary_children[0] + 0x44, 0x11, 0);
            for (index = 0; index < entry_count - 1; index++) {
                if (battle_actor_has_flag_1(target_actor) != 0) {
                    battle_command_insert_1_payload_word(0x2D, start_time + approach_time + data.buffer[index], target_actor, 0xFFU);
                } else {
                    battle_command_insert_2_payload_words(0x1D, start_time + approach_time + data.buffer[index], target_actor, 0xFF, 0x11);
                    {
                        s32 nextWord = data.buffer[index + 1];
                        hit_offset = data.buffer[index];
                        /*
                         * Insert the recovery pose only if the next marker is strictly
                         * farther away than the reaction length.
                         */
                        if (hit_react_duration < (nextWord - hit_offset)) {
                            battle_command_insert_2_payload_words(0x1D, start_time + approach_time + hit_offset + hit_react_duration,
                                target_actor, 0xFF, 0x12);
                        }
                    }
                }
            }
            if (is_critical != 0) {
                if (func_0020BFE4() != 0) {
                    battle_command_insert_actor_only(0x33, (start_time + approach_time + data.buffer[entry_count - 1]) - 0xA, target_actor);
                }
                battle_command_insert_2_payload_words(0x34, start_time + approach_time + data.buffer[entry_count - 1], target_actor, 0xFF,
                    (s32)weapon_element);
                /*
                 * Double the resolved amount without reapplying its cap. Only a critical
                 * can request displacement below.
                 */
                damage_amount *= 2;
            }
            if (weapon_element == 2) {
                secondary_class_change = battle_find_triggered_class_change(target_actor, 2);
            }
            action_byte = weapon_element;
            {
                /* Keep the actual copy-tail base local to this block. Folding
                 * it into the index expression changes the call delay slots. */
                s32 *copy_tail = (s32 *)((u8 *)&data + 76);
                last = copy_tail + entry_count;
            }
            /*
             * This path still computes the weapon mask when element 2 has selected a class
             * change.
             */
            hit_flag = battle_compute_unblocked_weapon_inflict_mask(source, target_actor);
            if (is_critical != 0) {
                crit_bonus = battle_actor_can_shift_back_row(target_actor);
            } else {
                crit_bonus = 0;
            }
            action_base_time = start_time + approach_time;
            battle_actor_schedule_damage(target_actor, 0, action_base_time + *last, damage_amount, action_byte,
                hit_flag & 0xFF, 1, crit_bonus);
            /*
             * A side zero source outside class 1 can gain or lose alignment on defeat.
             * Schedule its delta at the end of the attack pose.
             */
            if ((battle_actor_is_absent_or_has_flag_0(target_actor) != 0) &&
                (battle_actor_is_side_zero(source) != 0) && (battle_actor_secondary_class_is_one(source) == 0)) {
                alignment_delta = battle_compute_alignment_delta(source, target_actor);
                if (alignment_delta != 0) {
                    source->alignment = (u8)(source->alignment + alignment_delta);
                    battle_command_insert_1_payload_word(0x3F, action_base_time + anim_duration, source, alignment_delta);
                }
            }
            switch (secondary_class_change) {
            default:
                if (!battle_actor_is_absent_or_has_flag_0(target_actor) && !battle_actor_has_flag_1(target_actor)) {
                    battle_schedule_and_apply_secondary_class_change(target_actor, start_time + approach_time + data.buffer[entry_count - 1],
                        secondary_class_change);
                    status_end_time = target_actor->scheduled_time;
                    if (window_end >= status_end_time) {
                        break;
                    }
                    window_end = status_end_time;
                }
            case 0:
                /* Keeping separate bounds checks preserves the reload order in KMC. */
                target_end_time = target_actor->scheduled_time;
                if (window_end < target_end_time) {
                    window_end = target_end_time;
                }
                break;
            }
        } else {
            can_guard = battle_art_get_class_response_byte(target_actor->primary_class_id.word, target_actor->secondary_class_id.word) & 0xFF;
            data.state.copy = *(LocalCopy *)((u8 *)target_actor->primary_children[0] + 0x44);
            func_001F0E64(&data.state.record, ((0 - (can_guard == 0)) & 0x17) | 0x15);
            hit_flag = func_001F197C(target_actor, &data.state.evaluator, 0);
            miss_base_time = start_time + approach_time;
            battle_command_insert_1_payload_word(0xE, miss_base_time + data.buffer[0], target_actor, 0xFFU);
            target_child_ptr = target_actor->primary_children[0];
            evade_recover_time = miss_base_time + data.buffer[entry_count - 1] + hit_flag;
            data.state.copy = *(LocalCopy *)(target_child_ptr + 0x44);
            recover_anim_id = 0x18;
            if (can_guard != 0) {
                recover_anim_id = 0x16;
            }
            func_001F0E64(&data.state.record, recover_anim_id);
            step_anim_time = func_001F197C(target_actor, &data.state.evaluator, 0);
            battle_command_insert_1_payload_word(0xF, evade_recover_time, target_actor, 0xFFU);
            /*
             * The first miss duration enters twice. The lower bound is last contact plus
             * twice the first duration plus the second.
             */
            hit_flag += step_anim_time;
            evade_end_time = evade_recover_time + hit_flag;
            if (target_actor->scheduled_time < evade_end_time) {
                target_actor->scheduled_time = evade_end_time;
            }
            target_end_time = target_actor->scheduled_time;
            if (window_end < target_end_time) {
                window_end = target_end_time;
            }
        }
        if (func_0020BFE4() != 0) {
            return_duration = battle_actor_compute_target_return_time(source, target_actor, target_col, target_row, (s32)source->world_x,
                (s32)source->world_z);
            battle_command_insert_2_payload_words(8, start_time + approach_time + anim_duration, source, 0xFF,
                          (source->secondary_class_id.word == 0x4A) ? 7 : 0xB);
            battle_command_insert_2_payload_words(9, start_time + approach_time + anim_duration + return_duration, source, 0xFF, 0xC);
        }
        /*
         * The actor waits for its own return. The caller advances by approach plus the
         * active window, with any positive remainder stored separately at +0x8C.
         */
        ((ResolutionObject *)source)->field84 = approach_time;
        active_window = window_end - window_start;
        ((ResolutionObject *)source)->field88 = active_window;
        recovery_delta = (anim_duration + return_duration) - active_window;
        ((ResolutionObject *)source)->field8C = recovery_delta;
        if (recovery_delta < 0) {
            ((ResolutionObject *)source)->field8C = 0;
        }
        result_flag = 1;
        source->scheduled_time = (s32)(start_time + approach_time + anim_duration + return_duration);
        next_out_time = start_time + ((ResolutionObject *)source)->field84 + ((ResolutionObject *)source)->field88;
    }
    *outWord = next_out_time;
    return 1;
}

/*
 * Resolve action kind 1 for record. Spend the action and return zero if no target is found,
 * one for either a hit or miss. The input time constrains the start or first marker.
 * Publish the later of the attack and target end times through out_time.
 */
static s32 func_0022BFF8(void *record, s32 *out_time) {
    s32 buffer[6];
    s32 *time_out;
    s32 first_time;
    s32 end_time;
    s32 duration;
    u16 selector_id;
    s32 secondary_result;
    s32 tail_end, tail_pre, tail_first, tail_duration, tail_last, result;
    u8 *bridge_data;
    s32 action_byte;
    u32 loaded;
    u32 early_loaded;
    s32 event_selector;
    s32 early_input_time;
    s32 target_end_time;
    s32 source_value;
    u32 sample0;
    s32 source_code0;
    s32 source_code1;
    s32 source_code2;
    u32 sample1;
    s32 value;
    s32 stream_code;
    s32 target58_0;
    s32 target_index;
    s32 increment;
    s32 target58_1;
    s32 record_time1;
    s32 record58_0;
    s32 status_end_time;
    s32 record58_1;
    s32 record_time0;
    s32 target_time0;
    s32 secondary_selector;
    s32 bridge_selector;
    s32 offset;
    s32 distance;
    s32 time;
    s32 field_code;
    s32 aux_value;
    s32 record_time2;
    s32 code_byte;
    s32 early_record_time;
    s32 adjust;
    u32 check_value;
    u32 latest_time;
    u32 early_latest_time;
    BattleRosterRecord *target;
    aux_value = 0;
    time_out = out_time;
    secondary_result = 0;
    bzero(buffer, 0x18);
    target_index = battle_select_kind_1_target_index(record);
    ((ResolutionObject *)record)->target_actor_index = target_index;
    if (target_index < 0) {
        early_record_time = ((BattleRosterRecord *)record)->scheduled_time;
        early_input_time = *time_out;
        if (early_record_time < early_input_time) {
            early_record_time = early_input_time;
        }
        early_loaded = (u32)g_battle_command_stream;
        ((BattleRosterRecord *)record)->scheduled_time = early_record_time;
        early_loaded = *(u32 *)&((BattleCommandStream *)early_loaded)->field_825[3];
        if (early_loaded < (u32)early_record_time) early_latest_time = early_record_time;
        else early_latest_time = early_loaded;
        ((BattleRosterRecord *)record)->scheduled_time = early_latest_time;
        battle_command_insert_actor_only(0x1C, (s32) early_latest_time, record);
        ((BattleRosterRecord *)record)->actions_used = (((BattleRosterRecord *)record)->actions_used + 1);
        *time_out = ((BattleRosterRecord *)record)->scheduled_time;
        return 0;
    }

    do {
        target = battle_roster_lookup_actor(target_index);
        stream_code = battle_art_get_action_pose_selector(((BattleRosterRecord *)record)->primary_class_id.word,
            ((BattleRosterRecord *)record)->secondary_class_id.word, (s32)((BattleRosterRecord *)record)->action_id,
            0) & 0xFF;
        duration = battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, stream_code, buffer);
        if (func_0020BFE4() != 0) {
            record_time0 = ((BattleRosterRecord *)record)->scheduled_time;
            /*
             * In this mode the first marker must reach both the requested and target times. The
             * other branch constrains the start without consulting target time.
             */
            time = *time_out - buffer[0];
            time = time & ((s32) ~time >> 0x1F);
            if (time < record_time0) {
                time = record_time0;
            }
            target_time0 = target->scheduled_time;
            if ((time + buffer[0]) < target_time0) {
                time = target_time0 - buffer[0];
            }
        } else {
            time = *time_out;
            record_time1 = ((BattleRosterRecord *)record)->scheduled_time;
            time = time & ((s32) ~time >> 0x1F);
            if (time < record_time1) {
                time = record_time1;
            }
        }
        selector_id = battle_actor_find_weapon(record);
        field_code = 0;
        if (selector_id != 0) {
            field_code = equipment_get_element(selector_id);
        }
        record_time2 = ((BattleRosterRecord *)record)->scheduled_time;
        if (record_time2 < time) {
            record_time2 = time;
        }
        loaded = (u32)g_battle_command_stream;
        ((BattleRosterRecord *)record)->scheduled_time = record_time2;
        loaded = *(u32 *)&((BattleCommandStream *)loaded)->field_825[3];
        if (loaded < (u32)record_time2) latest_time = record_time2;
        else latest_time = loaded;
        ((BattleRosterRecord *)record)->scheduled_time = latest_time;
        battle_command_insert_actor_only(0x1C, (s32) latest_time, record);
        time = ((BattleRosterRecord *)record)->scheduled_time;
        ((BattleRosterRecord *)record)->actions_used = (((BattleRosterRecord *)record)->actions_used + 1);
        source_value = battle_compute_accuracy_power(record);
        check_value = battle_compute_hit_chance(record, target,  source_value,  battle_compute_evasion_power(target));
        sample0 = rand();
        sample1 = rand();
        check_value = (u32) ((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100) < check_value;
        /* Both outcomes emit the element and command 6. */
        battle_command_insert_1_payload_word(0x3E, time, record, field_code & 0xFF);
        if (func_0020BFE4() != 0) {
            battle_command_insert_3_payload_words(6, time, record, 0xFF, stream_code, (s32)((BattleRosterRecord *)record)->action_id);
        } else {
            battle_command_insert_3_payload_words(6, time, record, 0, 0, (s32)((BattleRosterRecord *)record)->action_id);
            duration = 0xF;
            buffer[0] = 0xA;
        }
        end_time = time + duration;
        first_time = time + buffer[0];
        if (func_0020BFE4() != 0) {
            source_code0 = battle_roster_find_actor_index(record);
            battle_command_insert_4_payload_words(0x17, time + buffer[0], 0, 0x5E, field_code & 0xFF, source_code0,
                battle_roster_find_actor_index(target));
        }
        /* Compute the amount even on a miss, before choosing the response. */
        value = battle_resolve_single_attack_amount(record, target, 0, 0, 0);
        if (check_value != 0) {
            if (func_0020BFE4() != 0) {
                /* Delay contact by the absolute row difference when movement is enabled. */
                record58_0 = ((BattleRosterRecord *)record)->formation_row;
                target58_0 = target->formation_row;
                distance = record58_0 - target58_0;
                if (distance <= 0) {
                    distance = target58_0 - record58_0;
                }
            } else { distance = 0; }
            check_value = battle_actor_roll_luck_advantage(record, target);
            if (check_value != 0) {
                if (func_0020BFE4() != 0) {
                    battle_command_insert_actor_only(0x33, (time + buffer[0] + distance) - 0xA, target);
                }
                battle_command_insert_2_payload_words(0x34, time + buffer[0] + distance, target, 0xFF, field_code & 0xFF);
                value *= 2;
            }
            if (selector_id != 0) {
                aux_value = equipment_get_inflict_flags(selector_id);
            }
            /*
             * Element 2 requests trigger 2. Otherwise only an inflict byte equal to 8 requests
             * trigger 0. A selected change suppresses the usual weapon mask.
             */
            code_byte = field_code & 0xFF;
            if (code_byte == 2) {
                secondary_selector = 2;
            } else {
                secondary_selector = 0 - ((aux_value & 0xFF) != 8);
            }
            if (secondary_selector != -1) {
                secondary_result = battle_find_triggered_class_change(target,  secondary_selector);
            }
            aux_value = 0;
            if (secondary_result == 0) {
                aux_value = battle_compute_unblocked_weapon_inflict_mask(record, target);
            }
            action_byte = field_code & 0xFF;
            if (check_value != 0) {
                adjust = battle_actor_can_shift_back_row(target);
            } else {
                adjust = 0;
            }
            battle_actor_schedule_damage(target, 0, time + buffer[0] + distance, value, action_byte, aux_value & 0xFF, 1,
                adjust);
            if (func_0020BFE4() != 0) {
                source_code1 = battle_roster_find_actor_index(record);
                battle_command_insert_4_payload_words(0x17, (time + buffer[0] + distance) - 3, 0, 0x5D, field_code & 0xFF, source_code1,
                    battle_roster_find_actor_index(target));
            }
            if ((battle_actor_is_absent_or_has_flag_0(target) != 0) && (battle_actor_is_side_zero(record) != 0) &&
                (battle_actor_secondary_class_is_one(record) == 0)) {
                increment = battle_compute_alignment_delta(record, target);
                if (increment != 0) {
                    ((BattleRosterRecord *)record)->alignment = (((BattleRosterRecord *)record)->alignment + increment);
                    battle_command_insert_1_payload_word(0x3F, time + buffer[0] + distance, record, increment);
                }
            }
            if ((secondary_result != 0) && (battle_actor_is_absent_or_has_flag_0(target) == 0) &&
                (battle_actor_has_flag_1(target) == 0)) {
                battle_schedule_and_apply_secondary_class_change(target, time + buffer[0] + distance, secondary_result);
                status_end_time = target->scheduled_time;
                if (end_time >= status_end_time) {
                    break;
                }
                end_time = status_end_time;
            }
        } else {
            aux_value = battle_art_get_class_response_byte(target->primary_class_id.word, target->secondary_class_id.word) & 0xFF;
            if (func_0020BFE4() != 0) {
                record58_1 = ((BattleRosterRecord *)record)->formation_row;
                target58_1 = target->formation_row;
                offset = record58_1 - target58_1;
                if (offset <= 0) {
                    offset = target58_1 - record58_1;
                }
            } else { offset = 4; }
            /*
             * The source response byte subtracts four or three. The target response byte
             * selects the two reaction poses.
             */
            offset = offset - ((battle_art_get_class_response_byte(((BattleRosterRecord *)record)->primary_class_id.word,
                ((BattleRosterRecord *)record)->secondary_class_id.word) & 0xFF) ? 4 : 3);
            check_value = time + buffer[0] + offset;
            battle_command_insert_1_payload_word(0xE, check_value, target, 0xFF);
            value = battle_evaluate_playback_length((u8 *)target->primary_children[0] + 0x44, ((0 - (aux_value == 0)) & 0x17) | 0x15, 0);
            if ((battle_art_get_class_response_byte(target->primary_class_id.word, target->secondary_class_id.word) & 0xFF) &&
                (func_0020BFE4() != 0)) {
                if (battle_actor_is_side_one(target) != 0) {
                    event_selector = 0x60;
                } else { event_selector = 0x5F; }
                source_code2 = battle_roster_find_actor_index(record);
                battle_command_insert_4_payload_words(0x17, check_value, 0, event_selector, field_code & 0xFF, source_code2,
                    battle_roster_find_actor_index(target));
            }
            battle_command_insert_1_payload_word(0xF, check_value + value, target, 0xFF);
            bridge_data = (u8 *)target->primary_children[0] + 0x44;
            bridge_selector = 0x18;
            if (aux_value != 0) {
                bridge_selector = 0x16;
            }
            value += battle_evaluate_playback_length(bridge_data, bridge_selector, 0);
            target->scheduled_time = check_value + value;
        }
        target_end_time = target->scheduled_time;
        if (end_time < target_end_time) {
            end_time = target_end_time;
        }
    } while (0);

    /*
     * The active interval starts at the first marker. Only the caller's time includes the
     * lead, so the actor can be scheduled earlier by that amount.
     */
    tail_end = end_time - first_time;
    tail_pre = buffer[0];
    ((ResolutionObject *)record)->field88 = tail_end;
    /* These accesses retain the three retail post-store field reloads. */
    tail_duration = ((volatile ResolutionObject *)record)->field88;
    ((ResolutionObject *)record)->field84 = tail_pre;
    tail_first = ((volatile ResolutionObject *)record)->field84;
    tail_last = ((volatile ResolutionObject *)record)->field88;
    result = 1;
    ((ResolutionObject *)record)->field8C = 0;
    ((BattleRosterRecord *)record)->scheduled_time = time + tail_duration;
    *time_out = time + tail_first + tail_last;
    return result;
}

/*
 * Resolve the paired child attack for secondary class 10, 25 or 123. A failed target search
 * spends the action and returns zero. Otherwise one roll controls both children. Return one
 * and advance *out_time by the lead and active window from the chosen start.
 */
static s32 func_0022C78C(void *record, s32 *out_time) {
    union {
        LocalCopy copy;
        Func001F0E64Record record;
        Func001F197CState evaluator;
    } local;
    s32 local_buffer[6];
    s32 * time_out;
    s32 local_duration;
    s32 return_duration;
    s32 local_start;
    s32 buffer_add;
    u8 target_column_low;
    u8 target_row_low;
    s32 local_effect;
    s32 local_hit;
    s32 action_byte, event_time, return_column, return_row, tail84, tail88;
    s32 mode0;
    s32 mode1;
    s32 event_selector;
    s32 target_time0;
    s32 early_input_time;
    s32 stream_code1;
    s32 code_byte;
    s32 time0;
    s32 selector0;
    s32 duration0;
    s32 time1;
    s32 source_value;
    u32 sample0;
    s32 time2;
    s32 event_start;
    s32 time3;
    s32 time4;
    s32 time5;
    u32 sample1;
    s32 field_code;
    s32 offset;
    s32 stream_code0;
    s32 target_index;
    s32 increment;
    s32 tail_duration;

    s32 target_time1;
    s32 end_delta;
    s32 secondary_selector;
    s32 bridge_selector;
    s32 aux_value;
    s32 time;
    s32 end_time;
    s32 record_time;
    s32 early_record_time;
    s32 event_delta;
    s32 candidate_end_time, miss_mask;
    s32 adjust;
    u32 check_value;
    u32 loaded, early_loaded, allocation_value;
    register u32 latest_time;
    register u32 early_latest_time;
    ChildView *second_child;
    void *entry1;
    BattleRosterRecord *target;
    time = 0;
    time_out = out_time;
    local_effect = 0;
    return_duration = 0;
    bzero(local_buffer, 0x18);
    target_index = battle_select_front_row_first_target_index(record);
    ((ResolutionObject *)record)->target_actor_index = target_index;
    if (target_index < 0) {
        early_record_time = ((BattleRosterRecord *)record)->scheduled_time;
        early_input_time = *time_out;
        if (early_record_time < early_input_time) {
            early_record_time = early_input_time;
        }
        early_loaded = (u32)g_battle_command_stream;
        ((BattleRosterRecord *)record)->scheduled_time = early_record_time;
        early_loaded = *(u32 *)&((BattleCommandStream *)early_loaded)->field_825[3];
        if (early_loaded < (u32)early_record_time) early_latest_time = early_record_time;
        else early_latest_time = early_loaded;
        ((BattleRosterRecord *)record)->scheduled_time = early_latest_time;
        battle_command_insert_actor_only(0x1C, (s32) early_latest_time, record);
        ((BattleRosterRecord *)record)->actions_used = (((BattleRosterRecord *)record)->actions_used + 1);
        *time_out = ((BattleRosterRecord *)record)->scheduled_time;
        return 0;
    }
    target = battle_roster_lookup_actor(target_index);
    target_column_low = ((u8 *)&target->formation_column)[3];
    target_row_low = ((u8 *)&target->formation_row)[3];
    source_value = battle_compute_accuracy_power(record);
    check_value = battle_compute_hit_chance(record, target,  source_value,  battle_compute_evasion_power(target));
    sample0 = rand();
    sample1 = rand();
    check_value = (u32) ((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | rand()) % 100) < check_value;
    local.copy = *(LocalCopy *)((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44);
    mode0 = 0;
    if (check_value == 0) {
        if (battle_art_get_class_response_byte(target->primary_class_id.word, target->secondary_class_id.word) & 0xFF) {
            mode0 = 2;
        } else {
            mode0 = 1;
        }
    }
    stream_code0 = battle_art_get_action_pose_selector(((BattleRosterRecord *)record)->primary_class_id.word,
        ((BattleRosterRecord *)record)->secondary_class_id.word, (s32)((BattleRosterRecord *)record)->action_id, mode0);
    func_001F0E64(&local.record, stream_code0 & 0xFF);
    func_001F197C(record, &local.evaluator, local_buffer);
    if (func_0020BFE4() != 0) {
        second_child = ((BattleRosterRecord *)record)->primary_children[1];
        time = battle_actor_compute_target_approach_time(record, target, second_child->pos[0], second_child->pos[2]);
    } else {
        local_buffer[0] = 0;
    }
    /*
     * The lead combines child zero's first marker and child one's travel time. Both terms
     * are zero with movement off.
     */
    offset = time + local_buffer[0];
    record_time = *time_out;
    time = record_time - offset;
    if (time < 0) time = 0;
    record_time = ((BattleRosterRecord *)record)->scheduled_time;
    if (time < record_time) {
        time = record_time;
    }
    target_time0 = target->scheduled_time;
    if ((time + offset) < target_time0) {
        time = target_time0 - offset;
    }
    if (record_time < time) {
        record_time = time;
    }
    loaded = (u32)g_battle_command_stream;
    ((BattleRosterRecord *)record)->scheduled_time = record_time;
    loaded = *(u32 *)&((BattleCommandStream *)loaded)->field_825[3];
    if (loaded < (u32)record_time) latest_time = record_time;
    else latest_time = loaded;
    ((BattleRosterRecord *)record)->scheduled_time = latest_time;
    battle_command_insert_actor_only(0x1C, (s32) latest_time, record);
    time = ((BattleRosterRecord *)record)->scheduled_time;
    ((BattleRosterRecord *)record)->actions_used = (((BattleRosterRecord *)record)->actions_used + 1);
    if (func_0020BFE4() != 0) {
        /* Masks 1 and 2 select separate children. Only child one moves toward the target. */
        battle_command_insert_2_payload_words(0x1D, time, record, 1, stream_code0 & 0xFF);
        battle_command_insert_2_payload_words(0x1D, time, record, 2, 7);
        battle_command_insert_3_payload_words(2, time + local_buffer[0], record, 2, ((ResolutionObject *)record)->target_actor_index, 5);
    }
    entry1 = ((BattleRosterRecord *)record)->primary_children[1];
    local.copy = *(LocalCopy *)((u8 *)((BattleRosterRecord *)record)->primary_children[1] + 0x44);
    mode1 = 0;
    if (check_value == 0) {
        if (battle_art_get_class_response_byte(target->primary_class_id.word, target->secondary_class_id.word) & 0xFF) {
            mode1 = 2;
        } else {
            mode1 = 1;
        }
    }
    time2 = time + offset;
    stream_code1 = battle_art_get_action_pose_selector(((BattleRosterRecord *)record)->primary_class_id.word,
        ((BattleRosterRecord *)record)->secondary_class_id.word, (s32)((BattleRosterRecord *)record)->action_id,
        mode1) & 0xFF;
    func_001F0E64(&local.record, stream_code1);
    /* Child one's marker replaces child zero's marker for damage timing. */
    local_duration = func_001F197C(record, &local.evaluator, local_buffer);
    if (func_0020BFE4() != 0) {
        if (check_value != 0) {
            battle_command_insert_3_payload_words(6, time2, record, 2, stream_code1, (s32)((BattleRosterRecord *)record)->action_id);
        } else {
            battle_command_insert_3_payload_words(7, time2, record, 2, stream_code1, (s32)((BattleRosterRecord *)record)->action_id);
        }
    } else {
        if (check_value != 0) {
            battle_command_insert_3_payload_words(6, time2, record, 0, 0, (s32)((BattleRosterRecord *)record)->action_id);
        } else {
            battle_command_insert_3_payload_words(7, time2, record, 0, 0, (s32)((BattleRosterRecord *)record)->action_id);
        }
        /* The shortened path uses duration 20 and contact at 15. */
        local_duration = 0x14;
        local_buffer[0] = 0xF;
    }
    field_code = equipment_get_element(battle_actor_find_weapon(record) & 0xFFFF);
    buffer_add = local_buffer[0];
    end_time = time2;
    end_time += local_duration;
    /* Unsigned negation/subtraction retains the word-sized sum and pinned
     * GCC operand order. Direct sums commute the addu at retail +0x450. */
    buffer_add = (s32)(0U - (u32)buffer_add);
    buffer_add = (s32)((u32)time2 - (u32)buffer_add);
    /*
     * Start the effect five units before contact. The damage command still uses the marker.
     */
    event_start = buffer_add - 5;
    local_start = time2;
    if (check_value != 0) {
        code_byte = field_code & 0xFF;
        /* Pinned GCC allocation: the equivalent simpler form changes retail
         * register allocation (15 native word differences). */
        allocation_value = (u32)code_byte | (u32)event_start;
        code_byte = allocation_value & (u32)code_byte;
        battle_command_insert_1_payload_word(0x3E, time, record, code_byte);
        if (func_0020BFE4() != 0) {
            battle_command_insert_4_payload_words(0x17, event_start, 0, 0x5D, code_byte, battle_roster_find_actor_index(record),
                ((ResolutionObject *)record)->target_actor_index);
        }
        if (event_start < local_start) {
            local_start = event_start;
        }
        if (func_0020BFE4() != 0) {
            event_delta = 0x19;
        } else {
            event_delta = 5;
        }
        candidate_end_time = event_delta + event_start;
        if (end_time < candidate_end_time) {
            end_time = candidate_end_time;
        }
    } else if (battle_art_get_class_response_byte(target->primary_class_id.word, target->secondary_class_id.word) & 0xFF) {
        if (battle_actor_is_side_one(target) != 0) {
            event_selector = 0x60;
        } else {
            event_selector = 0x5F;
        }
        if (func_0020BFE4() != 0) {
            battle_command_insert_4_payload_words(0x17, event_start, 0, event_selector, field_code & 0xFF,
                battle_roster_find_actor_index(record), ((ResolutionObject *)record)->target_actor_index);
        }
        if (event_start < local_start) {
            local_start = event_start;
        }
        miss_mask = 0xF;
        if (func_0020BFE4() == 0) miss_mask = 0;
        miss_mask |= 5;
        candidate_end_time = event_start + miss_mask;
        if (end_time < candidate_end_time) {
            end_time = candidate_end_time;
        }
    }
    if (check_value != 0) {
        /*
         * Roll luck before computing the amount. A critical doubles it and permits a row
         * shift.
         */
        local_hit = battle_actor_roll_luck_advantage(record, target);
        check_value = battle_resolve_single_attack_amount(record, target, 0, 0, 0);
        if (local_hit != 0) {
            if (func_0020BFE4() != 0) {
                battle_command_insert_actor_only(0x33, (time + offset + local_buffer[0]) - 0xA, target);
            }
            battle_command_insert_2_payload_words(0x34, time + offset + local_buffer[0], target, 0xFF, field_code & 0xFF);
            check_value *= 2;
        }
        /* As in kind 1, a selected change replaces the ordinary weapon infliction test. */
        selector0 = equipment_get_inflict_flags(battle_actor_find_weapon(record) & 0xFFFF);
        if ((field_code & 0xFF) == 2) {
            secondary_selector = 2;
        } else {
            secondary_selector = 0 - ((selector0 & 0xFF) != 8);
        }
        if (secondary_selector != -1) {
            local_effect = battle_find_triggered_class_change(target,  secondary_selector);
        }
        aux_value = 0;
        if (local_effect == 0) {
            aux_value = battle_compute_unblocked_weapon_inflict_mask(record, target);
        }
        action_byte = field_code & 0xFF;
        if (local_hit != 0) {
            adjust = battle_actor_can_shift_back_row(target);
        } else {
            adjust = 0;
        }
        time0 = time + offset;
        /* Pinned GCC allocation: the equivalent simpler form changes retail
         * register allocation (42 native word differences). */
        allocation_value = check_value | (u32)end_time;
        check_value = allocation_value & check_value;
        battle_actor_schedule_damage(target, 0, time0 + local_buffer[0], check_value, action_byte, aux_value & 0xFF, 1,
            adjust);
        /* Alignment and any surviving class change use the end of child one's attack pose. */
        if ((battle_actor_is_absent_or_has_flag_0(target) != 0) && (battle_actor_is_side_zero(record) != 0) &&
            (battle_actor_secondary_class_is_one(record) == 0)) {
            increment = battle_compute_alignment_delta(record, target);
            if (increment != 0) {
                event_time = time0 + local_duration;
                ((BattleRosterRecord *)record)->alignment = (((BattleRosterRecord *)record)->alignment + increment);
                battle_command_insert_1_payload_word(0x3F, event_time, record, increment);
            }
        }
        if ((local_effect != 0) && (battle_actor_is_absent_or_has_flag_0(target) == 0) &&
            (battle_actor_has_flag_1(target) == 0)) {
            battle_schedule_and_apply_secondary_class_change(target, time + offset + local_duration, local_effect);
            target_time1 = target->scheduled_time;
            if (end_time < target_time1) {
                end_time = target_time1;
            }
        }
    } else {
        selector0 = battle_art_get_class_response_byte(target->primary_class_id.word, target->secondary_class_id.word) & 0xFF;
        time3 = time + offset + local_buffer[0];
        local.copy = *(LocalCopy *)((u8 *)target->primary_children[0] + 0x44);
        func_001F0E64(&local.record, ((0 - (selector0 == 0)) & 0x17) | 0x15);
        check_value = func_001F197C(target, &local.evaluator, 0);
        battle_command_insert_1_payload_word(0xE, time3, target, 0xFF);
        time4 = time3 + check_value;
        local.copy = *(LocalCopy *)((u8 *)target->primary_children[0] + 0x44);
        bridge_selector = 0x18;
        if (selector0 != 0) {
            bridge_selector = 0x16;
        }
        func_001F0E64(&local.record, bridge_selector);
        duration0 = func_001F197C(target, &local.evaluator, 0);
        battle_command_insert_1_payload_word(0xF, time4, target, 0xFF);
        /* The miss end includes the first reaction length twice and the second once. */
        check_value += duration0;
        candidate_end_time = time4 + check_value;
        if (target->scheduled_time < candidate_end_time) {
            target->scheduled_time = candidate_end_time;
        }
        /* Only misses and scheduled class changes merge the target's end into this window. */
        target_time1 = target->scheduled_time;
        if (end_time < target_time1) {
            end_time = target_time1;
        }
    }
    time1 = time + offset;
    /* Pinned GCC allocation: the equivalent simpler form changes retail
     * register allocation (5 native word differences). */
    allocation_value = (u32)time1 | (u32)local_duration;
    time1 = allocation_value & (u32)time1;
    /* Pinned GCC allocation: the equivalent simpler form changes retail
     * register allocation (5 native word differences). */
    allocation_value = (u32)time1 | (u32)local_start;
    time1 = allocation_value & (u32)time1;
    time5 = time1 + local_duration;
    if (func_0020BFE4() != 0) {
        return_column = target_column_low;
        return_row = target_row_low;
        return_duration = battle_actor_compute_target_return_time(record, target, return_column, return_row,
            ((ChildView *)((BattleRosterRecord *)record)->primary_children[1])->pos[0],
            ((ChildView *)((BattleRosterRecord *)record)->primary_children[1])->pos[2]);
        battle_command_insert_2_payload_words(8, time5, record, 2, 0xB);
    }
    /* Complete the return even when the travel calculation was skipped. */
    battle_command_insert_2_payload_words(9, time5 + return_duration, record, 2, 0xC);
    ((ResolutionObject *)record)->field84 = offset;
    end_delta = end_time - local_start;
    ((ResolutionObject *)record)->field88 = end_delta;
    tail_duration = (local_duration + return_duration) - end_delta;
    ((ResolutionObject *)record)->field8C = tail_duration;
    if (tail_duration < 0) {
        ((ResolutionObject *)record)->field8C = 0;
    }
    tail84 = ((ResolutionObject *)record)->field84;
    tail88 = ((ResolutionObject *)record)->field88;
    time5 = return_duration;
    ((BattleRosterRecord *)record)->scheduled_time = (time1 + local_duration + time5);
    *time_out = time + tail84 + tail88;
    return 1;
}

/* === Single actor target packets === */
/*
 * Build a packet for source, simulate each result and queue the matching strike commands.
 * Return zero after spending the action on an empty packet unless the action is 0x29.
 * Otherwise return one and advance *out_time through the group and any excluded actors'
 * returns.
 */
static s32 func_0022D14C(BattleRosterRecord *source, s32 *out_time)
{
    struct {
        LocalPacket packet;
        s32 buffer[6];
        BattleRosterRecord *excluded[6];
    } prefix;
    struct {
        s32 x0, y0, x1, y1;
        u8 value;
    } coords;
    s32 pair[2];
    s32 ids[12];
    s32 effects[12];
    s32 emit_code;
    s32 emit_extra;

    s32 effect_id;
    s32 start_time;
    s32 action_time;
    s32 anim_duration;
    s32 approach_time;
    s32 step_anim_time;
    s32 return_duration;
    s32 mid_x;
    s32 mid_z;
    s32 max_end_time;
    u8 cast_anim_id;
    u32 effect_amount;
    u8 element_id;
    s32 excluded_count;
    u8 has_target_slot;
    s32 retained_count;
    s32 class_change_id;
    s32 *packet_next_words;
    s32 element_arg;
    s32 *packet_words;
    s16 outcome_flags;
    s32 *target_word_ptr;
    s32 *sched_word_ptr;
    s32 *scan_word_ptr;
    s32 min_start_time;
    s32 actor_z;
    s32 actor_sched_time;
    s32 target_slot_id;
    s32 raw_target_slot;
    u32 rand_lo_qtr;
    s32 row_slot;
    s32 recoil_base_time;
    s32 emit_base_time;
    u32 rand_hi_excl;
    s32 row_attack_id;
    u32 rand_hi_dodge;
    u32 rand_hi_hit;
    u32 rand_hi_half;
    u32 rand_mid_excl;
    s32 excl_return_time;
    u32 rand_mid_dodge;
    u32 rand_mid_hit;
    u32 rand_mid_half;
    u32 rand_hi_qtr;
    u32 rand_mid_qtr;
    s32 hit_base_time;
    s32 halved_amount;
    s32 transform_class;
    s32 recoil_damage;
    s32 recoil_heal;
    s32 actor_end_time;
    s32 next_global_time;
    s32 src_x;
    s32 src_z;
    s32 step_dur;
    s32 target_end_time;
    s32 impact_time;
    s32 elapsed_window;
    s32 excl_end_time;
    s32 dst_x;
    s32 dst_z;
    s32 start_x;
    s32 adjusted_out_time;
    s32 clamped_out_time;
    s32 member_sched_time;
    s32 excl_sched_time;
    u8 effect_elem_byte;
    s32 dup_scan_idx;
    s32 dodge_time;
    s32 dup_count;
    s32 out_list_len;
    s32 delta_z;
    s32 class_change_mode;
    s32 finish_idx;
    s32 entry_offset;
    s32 delta_x;
    s32 target_idx;
    s32 compact_idx;
    s32 mid_dx;
    s32 empty_sched_time;
    s32 final_sched_time;
    s32 apply_secondary;
    s32 target_hit;
    u16 *compact_acc_src;
    u16 *compact_dmg_src;
    u16 shifted_dmg;
    u32 hit_chance;
    u32 half_hp;
    u32 clamped_empty_time;
    u32 clamped_final_time;
    u8 *compact_flag_src;
    u8 *compact_flag_dst;
    u8 base_anim_id;
    u8 action_kind_val;
    u32 alignment_delta;
    u8 anim_flags;
    s32 raw_element;
    u8 *anim_entry;
    BattleRosterRecord *excluded_actor;
    void *pos_actor;
    u16 *target_half_ptr;
    BattleRosterRecord *filter_actor;
    BattleRosterRecord *finish_actor;
    BattleCommandStream *group_stream;
    BattleCommandStream *end_stream;
    BattleRosterRecord *target_actor;
    BattleRosterRecord *sched_actor;

    anim_duration = 0;
    mid_x = 0;
    mid_z = 0;
    cast_anim_id = 0;
    effect_amount = 0;
    bzero(&prefix.buffer[0], 0x18);
    effect_id = battle_attack_id_to_effect_id(((u8 *)&source->action_id)[3]) & 0xFF;
    excluded_count = 0;
    has_target_slot = 0;
    battle_build_action_target_packet(&prefix.packet.descriptor, ((u8 *)&source->action_id)[3], source);
    raw_element = g_battle_action_table[source->action_id].bytes[1];
    element_id = raw_element;
    target_actor = 0;
    return_duration = 0;
    step_anim_time = 0;
    approach_time = 0;
    max_end_time = 0;
    /*
     * Map 9 and 13 to 1, 10 and 14 to 2, 11 to 3 and 12 to 4. Code 8 instead asks the
     * source for an equipment element.
     */
    if ((u32)(raw_element - 9) < 6U) {
        switch (element_id) {
        case 11:
            element_id = 3;
            break;
        case 12:
            element_id = 4;
            break;
        case 9:
        case 13:
            element_id = 1;
            break;
        case 10:
        default:
            element_id = 2;
            break;
        }
    } else if (element_id == 8) {
        element_id = (u8)battle_actor_resolve_equipment_element(source);
    }
    /*
     * Action 0x29 sets aside movement type 1 actors with bits 1 through 3 clear. Compact
     * the other IDs and both selectors together. The excluded list has six slots.
     */
    if ((s32)source->action_id == 0x29) {
        retained_count = 0;
        excluded_count = 0;
        target_idx = 0;
        while (target_idx < prefix.packet.descriptor.count) {
            s32 *filter_words = prefix.packet.words + target_idx;
            filter_actor = battle_roster_lookup_actor(filter_words[4]);
            if ((battle_actor_has_flag_1(filter_actor) != 0) || (battle_actor_has_flag_3(filter_actor) != 0) ||
                (battle_actor_has_flag_2(filter_actor) != 0) ||
                ((class_get_movement_type((filter_actor->primary_class_id.bytes.low),
                (filter_actor->secondary_class_id.bytes.low)) & 0xFF) != 1)) {
                prefix.packet.descriptor.ids[retained_count] = filter_words[4];
                prefix.packet.descriptor.halfwords[retained_count] = prefix.packet.descriptor.halfwords[target_idx];
                prefix.packet.descriptor.bytes[retained_count] = prefix.packet.descriptor.bytes[target_idx];
                retained_count += 1;
            } else {
                prefix.excluded[excluded_count] = filter_actor;
                excluded_count += 1;
            }
            target_idx += 1;
        }
        prefix.packet.descriptor.count = retained_count;
    }
    if (prefix.packet.descriptor.count == 0) {
        if ((s32)source->action_id != 0x29) {
            empty_sched_time = source->scheduled_time;
            min_start_time = *out_time;
            if (empty_sched_time < min_start_time) {
                empty_sched_time = min_start_time;
            }
            {
                BattleCommandStream *empty_stream = g_battle_command_stream;
                u32 empty_bound;
                source->scheduled_time = empty_sched_time;
                empty_bound = *(u32 *)&empty_stream->field_825[3];
                clamped_empty_time = empty_bound < (u32)empty_sched_time
                    ? (u32)empty_sched_time : empty_bound;
            }
            source->scheduled_time = (s32)clamped_empty_time;
            battle_command_insert_actor_only(0x1C, (s32)clamped_empty_time, source);
            source->actions_used++;
            *out_time = source->scheduled_time;
            return 0;
        }
    }
    /*
     * For roster IDs the evaluator replaces accuracy selectors with hit numerators and
     * fills the signed amount array. Only the first contributor is present.
     */
    battle_evaluate_combined_attack_amounts(&prefix.packet.descriptor, source, (BattleRosterRecord *)0,
        (BattleRosterRecord *)0);
    if (func_0020BFE4() != 0) {
        if ((u32)(source->action_kind - 4) < 2U) {
            /*
             * Each four-byte row gives an action, secondary class, pose flags and marker
             * time. A zero action ends the scan. Later matches can replace earlier ones.
             */
            u8 *animation_table = D_801D073C;
            prefix.buffer[0] = 0;
            cast_anim_id = 0;
            anim_duration = 0;
            if (animation_table[0] != 0) {
                entry_offset = 0;
                do {
                    anim_entry = (u8 *)((u32)entry_offset + (u32)animation_table);
                    if ((anim_entry[0] == (s32)source->action_id) && (anim_entry[1] == source->secondary_class_id.word)) {
                        anim_flags = anim_entry[2];
                        /*
                         * Low six bits select the pose. Increment for 0x80 on a false
                         * column comparison or 0x40 on a true comparison.
                         */
                        base_anim_id = anim_flags & 0x3F;
                        cast_anim_id = base_anim_id;
                        if ((anim_flags & 0x80) && (battle_formation_compare_columns_by_side(source,
                            battle_roster_lookup_actor(prefix.packet.descriptor.ids[0])) == 0)) {
                            cast_anim_id = base_anim_id + 1;
                        }
                        if ((D_801D073C[entry_offset + 2] & 0x40) && (battle_formation_compare_columns_by_side(source,
                            battle_roster_lookup_actor(prefix.packet.descriptor.ids[0])) != 0)) {
                            cast_anim_id += 1;
                        }
                        anim_duration = battle_evaluate_playback_length((u8 *)source->primary_children[0] + 0x44, cast_anim_id, 0);
                        prefix.buffer[0] = (s32)D_801D073C[entry_offset + 3];
                    }
                    entry_offset += 4;
                    animation_table = D_801D073C;
                } while (*(u8 *)((u32)entry_offset + (u32)animation_table) != 0);
            }
        }
        if (source->action_kind == 5 && battle_actor_primary_class_is_135_136_or_161(source) == 0) {
            target_actor = battle_roster_lookup_actor(prefix.packet.descriptor.ids[0]);
            dst_x = (s32)target_actor->world_x;
            src_x = (s32)source->world_x;
            delta_x = dst_x - src_x;
            if (delta_x <= 0) {
                delta_x = src_x - dst_x;
            }
            dst_z = (s32)target_actor->world_z;
            src_z = (s32)source->world_z;
            delta_z = dst_z - src_z;
            if (delta_z <= 0) {
                delta_z = src_z - dst_z;
            }
            /* Intersect the approach with row 5 on side zero or row 3 otherwise. */
            mid_x = battle_formation_row_to_world_x(
                battle_actor_is_side_zero(source) != 0 ? 5 : 3);
            start_x = (s32)source->world_x;
            mid_dx = mid_x - start_x;
            /* The real divide/store tails merge after reload in GCC 2.7.2.
             * Their join keeps the predicate loads out of the divide block
             * and preserves the required quotient reload in both Y arms. */
            /*
             * Scale absolute Z distance by the fraction of X distance traveled, using
             * integer division. This assumes delta_x is nonzero.
             */
            if (mid_dx > 0) {
                mid_z = (s32)(delta_z * mid_dx) / delta_x;
            } else {
                mid_dx = start_x - mid_x;
                mid_z = (s32)(delta_z * mid_dx) / delta_x;
            }
            actor_z = (s32)source->world_z;
            if ((target_actor->formation_column) < source->formation_column) {
                mid_z = actor_z - mid_z;
            } else {
                mid_z += actor_z;
            }
            approach_time = battle_actor_compute_approach_time(source, (s32)source->world_x, (s32)source->world_z, mid_x, mid_z);
            step_dur = battle_evaluate_playback_length((u8 *)source->primary_children[0] + 0x44, 6U, 0);
            step_anim_time = step_dur;
            approach_time += step_dur;
        } else if (source->action_kind == 3) {
            cast_anim_id = battle_art_get_action_pose_selector(source->primary_class_id.word, source->secondary_class_id.word,
                class_get_row_attack_id(source->primary_class_id.bytes.low, source->secondary_class_id.bytes.low,
                battle_formation_row_to_rank(source->formation_row) & 0xFF) & 0xFF, 0);
            anim_duration = battle_evaluate_playback_length((u8 *)source->primary_children[0] + 0x44, cast_anim_id, &prefix.buffer[0]);
        }
    } else {
        /*
         * Without movement, the lead is just the five unit marker and the pose duration
         * stays zero.
         */
        prefix.buffer[0] = 5;
        approach_time = 0;
    }
    actor_sched_time = source->scheduled_time;
    /*
     * Subtract travel and marker from the requested time. The start itself must still reach
     * zero, source availability, all target times and the shared bound.
     */
    adjusted_out_time = *out_time - (prefix.buffer[0] + approach_time);
    clamped_out_time = adjusted_out_time & ((s32)~adjusted_out_time >> 0x1F);
    start_time = clamped_out_time;
    if (clamped_out_time < actor_sched_time) {
        start_time = actor_sched_time;
    }
    target_idx = 0;
    if (target_idx < prefix.packet.descriptor.count) {
        sched_word_ptr = prefix.packet.words;
        do {
            target_slot_id = sched_word_ptr[4];
            /*
             * IDs below 20 select roster slots. Larger IDs resolve through the occupant of
             * a formation position.
             */
            if (target_slot_id < 0x14) {
                sched_actor = battle_roster_lookup_actor(target_slot_id);
            } else {
                battle_target_to_formation_pos(target_slot_id, &coords.x0, &coords.y0);
                sched_actor = battle_roster_find_actor_at_position(coords.x0, coords.y0);
            }
            member_sched_time = (sched_actor->scheduled_time);
            if (start_time < member_sched_time) {
                start_time = member_sched_time;
            }
            target_idx += 1;
            sched_word_ptr++;
        } while (target_idx < prefix.packet.descriptor.count);
    }
    final_sched_time = source->scheduled_time;
    if (final_sched_time < start_time) {
        final_sched_time = start_time;
    }
    {
        BattleCommandStream *stream = g_battle_command_stream;
        u32 global_bound;
        source->scheduled_time = final_sched_time;
        global_bound = *(u32 *)&stream->field_825[3];
        clamped_final_time = global_bound < (u32)final_sched_time
            ? (u32)final_sched_time : global_bound;
    }
    source->scheduled_time = (s32)clamped_final_time;
    battle_command_insert_actor_only(0x1C, (s32)clamped_final_time, source);
    start_time = source->scheduled_time;
    action_time = start_time;
    source->actions_used++;
    /* Secondary class 0xA4 always sends 8 for command 0x3E. */
    if (source->secondary_class_id.word == 0xA4) {
        battle_command_insert_1_payload_word(0x3E, start_time, source, 8);
    } else {
        battle_command_insert_1_payload_word(0x3E, start_time, source, element_id);
    }
    if (func_0020BFE4() != 0) {
        s32 normal_emit_code;
        action_kind_val = source->action_kind;
        if (action_kind_val == 5) {
            /* Keep this local result separate across the real lookup call;
             * folding it into the persistent value changes retail registers. */
            s32 type5SumValue = start_time + approach_time;
            row_slot = battle_formation_row_to_rank(source->formation_row) & 0xFF;
            action_time = type5SumValue;
            row_attack_id = class_get_row_attack_id(source->primary_class_id.bytes.low,
                source->secondary_class_id.bytes.low, row_slot);
            battle_command_insert_3_payload_words(4, start_time, source, 0xFF, prefix.packet.descriptor.ids[0], (s32)action_kind_val);
            battle_command_insert_2_payload_words(5, action_time - step_anim_time, source, 0xFF, 6);
            battle_command_insert_4_payload_words(0xB, action_time, source, 0xFF, row_attack_id & 0xFF, effect_id, cast_anim_id);
        } else {
            normal_emit_code = class_get_row_attack_id(source->primary_class_id.bytes.low,
                source->secondary_class_id.bytes.low, battle_formation_row_to_rank(source->formation_row) & 0xFF) & 0xFF;
            emit_extra = cast_anim_id;
            battle_command_insert_4_payload_words(0xB, start_time, source, 0xFF, normal_emit_code, effect_id, emit_extra);
            /* Primary class 0x87 repeats this command on the next roster record. */
            if (source->primary_class_id.word == 0x87) {
                battle_command_insert_4_payload_words(0xB, start_time, source + 1, 0xFF, normal_emit_code, effect_id, emit_extra);
            }
        }
    } else {
        emit_code = class_get_row_attack_id(source->primary_class_id.bytes.low, source->secondary_class_id.bytes.low,
            battle_formation_row_to_rank(source->formation_row) & 0xFF) & 0xFF;
        battle_command_insert_4_payload_words(0xB, start_time, source, 0, emit_code, effect_id, 0);
        if (source->primary_class_id.word == 0x87) {
            battle_command_insert_4_payload_words(0xB, start_time, source + 1, 0, emit_code, effect_id, 0);
        }
    }
    group_stream = g_battle_command_stream;
    group_stream->group++;
    raw_target_slot = ((ResolutionObject *)source)->target_actor_index;
    /*
     * Queue results one unit after the effect marker. Undo this increment before inserting
     * the group's 0x16 command.
     */
    start_time += 1;
    /*
     * Preserve positions from 47 up, or from 20 to 46 when the occupant differs from the
     * first actor. Only some patterns use this extra list entry.
     */
    if (raw_target_slot >= 0x2F) {
        has_target_slot = 1;
    } else if (raw_target_slot >= 0x14) {
        battle_target_to_formation_pos(raw_target_slot, &coords.x1, &coords.y1);
        pos_actor = battle_roster_find_actor_at_position(coords.x1, coords.y1);
        if (battle_roster_lookup_actor(prefix.packet.descriptor.ids[0]) != pos_actor) {
            has_target_slot = 1;
        }
    }
    if (func_0020BFE4() != 0) {
        s32 excluded_time_base;
        target_idx = 0;
        if (target_idx < excluded_count) {
            excluded_time_base = start_time + approach_time;
            do {
                rand_hi_dodge = rand();
                rand_mid_dodge = rand();
                {
                    u32 random_low = rand();
                    rand_hi_dodge <<= 0x12;
                    rand_hi_dodge &= 0x0C000000;
                    rand_mid_dodge <<= 0xF;
                    rand_hi_dodge |= rand_mid_dodge;
                    rand_hi_dodge |= random_low;
                }
                /*
                 * Excluded actors begin 0 to 2 units after the result time, subject to
                 * their own schedules.
                 */
                dodge_time = excluded_time_base + prefix.buffer[0] + (rand_hi_dodge % 3);
                excluded_actor = prefix.excluded[target_idx];
                excl_sched_time = excluded_actor->scheduled_time;
                if (dodge_time < excl_sched_time) {
                    dodge_time = excl_sched_time;
                }
                battle_command_insert_1_payload_word(0x2E, dodge_time, excluded_actor, 0xFFU);
                target_idx += 1;
            } while (target_idx < excluded_count);
        }
    }
    target_idx = 0;
    if (target_idx < prefix.packet.descriptor.count) {
        packet_words = prefix.packet.words;
        packet_next_words = &prefix.packet.descriptor.ids[1];
        hit_base_time = start_time + approach_time;
        element_arg = (s32)element_id;
        do {
            u32 main_word_offset = (u32)(target_idx * 4);
            s32 *target_slot_ptr = (s32 *)(main_word_offset + (u32)packet_words);
            class_change_id = 0;
            target_actor = battle_roster_lookup_actor(target_slot_ptr[4]);
            if (target_actor != 0) {
                /*
                 * A null lookup skips this iteration. A defeated actor is removed from all
                 * four parallel input arrays and the shifted entry is retried.
                 */
                if (battle_actor_is_absent_or_has_flag_0(target_actor) != 0) {
                    compact_idx = target_idx;
                    if (target_idx < (prefix.packet.descriptor.count - 1)) {
                        {
                            u32 field_base = (u32)&prefix.packet.halves[49];
                            compact_dmg_src = (u16 *)((u32)(target_idx * 2) + field_base);
                        }
                        {
                            u32 field_base = (u32)&prefix.packet.bytes[86];
                            compact_flag_dst = (u8 *)((u32)target_idx + field_base);
                        }
                        {
                            u32 field_base = (u32)&prefix.packet.bytes[87];
                            compact_flag_src = (u8 *)((u32)target_idx + field_base);
                        }
                        {
                            u32 field_base = (u32)&prefix.packet.halves[29];
                            compact_acc_src = (u16 *)((u32)(target_idx * 2) + field_base);
                        }
                        do {
                            s32 *current_word = (s32 *)((u32)(compact_idx * 4) + (u32)packet_words);
                            s32 *next_word = (s32 *)((u32)(compact_idx * 4) + (u32)packet_next_words);
                            current_word[4] = *next_word;
                            ((BattleDispatchDescriptor *)packet_words)->halfwords[compact_idx] = (u16)*compact_acc_src;
                            compact_acc_src++;
                            *compact_flag_dst = *compact_flag_src;
                            shifted_dmg = *compact_dmg_src;
                            compact_flag_src += 1;
                            compact_dmg_src++;
                            ((BattleDispatchDescriptor *)packet_words)->values[compact_idx] = shifted_dmg;
                            compact_flag_dst += 1;
                            compact_idx += 1;
                        } while (compact_idx < (prefix.packet.descriptor.count - 1));
                    }
                    target_idx -= 1;
                    prefix.packet.descriptor.count -= 1;
                } else {
                    u32 hit_roll;
                    s32 evasion_power = battle_compute_evasion_power(target_actor);
                    target_half_ptr = (void *)((u32)(target_idx * 2) + (u32)packet_words);
                    /*
                     * Halfword indices 28 and 48 address the numerator at +0x38 and signed
                     * amount at +0x60 for this target.
                     */
                    hit_chance = battle_compute_hit_chance(source, target_actor, target_half_ptr[28], evasion_power);
                    rand_hi_hit = rand();
                    rand_mid_hit = rand();
                    hit_roll = ((rand_hi_hit << 0x12) & 0x0C000000) | (rand_mid_hit << 0xF) | rand();
                    effect_amount = (u32)(s16)target_half_ptr[48];
                    target_hit = hit_chance > (hit_roll % 100U);
                    /*
                     * Effect 4 overrides the amount with half current HP rounded down and
                     * clamped to [1, 9999].
                     */
                    if (prefix.packet.descriptor.header[2] == 4) {
                        half_hp = (u16)target_actor->hp >> 1;
                        effect_amount = half_hp;
                        if (half_hp == 0) {
                            effect_amount = 1;
                        }
                        if ((s32)effect_amount >= 0x2710) {
                            effect_amount = 0x270F;
                        }
                    }
                    /*
                     * Test 9 zeroes only the amount for classes 45 through 48. Test 3
                     * replaces the roll with an equipment category check. Successful
                     * outcomes still face protection.
                     */
                    if (prefix.packet.descriptor.header[3] == 9) {
                        effect_amount &= 0 - (battle_actor_secondary_class_is_45_to_48(target_actor) == 0);
                    } else if (prefix.packet.descriptor.header[3] == 3) {
                        target_hit = battle_actor_has_equipment_category_14_or_15(target_actor) == 0;
                    }
                    if (target_hit != 0) {
                        target_hit = battle_effect_passes_protection_check(prefix.packet.descriptor.header[1], target_actor);
                    }
                    apply_secondary = 0;
                    coords.value = 0;
                    /*
                     * Extra path 8 uses header[5] as the effect and header[7] as its test.
                     * Cases 4 and 11 require a hit and a fresh roll below half or a quarter
                     * of the original chance. Case 5 copies the hit.
                     */
                    if (prefix.packet.descriptor.header[4] == 8) {
                        coords.value = prefix.packet.descriptor.header[5];
                        switch (prefix.packet.descriptor.header[7]) {
                        case 4:
                            if (target_hit != 0) {
                                u32 halfMixedRandomWord;
                                rand_hi_half = rand();
                                rand_mid_half = rand();
                                halfMixedRandomWord = ((rand_hi_half << 0x12) & 0x0C000000) | (rand_mid_half << 0xF) | rand();
                                apply_secondary = (s32)hit_chance / 2;
                                if ((halfMixedRandomWord % 100U) < (u32)apply_secondary) {
                                    apply_secondary = 1;
                                } else {
                                    apply_secondary = 0;
                                }
                            }
                            break;
                        case 5:
                            apply_secondary = target_hit;
                            break;
                        case 6:
                            /*
                             * Case 6 also requires lethal or equal damage. Case 2 enters
                             * directly at success regardless of the hit.
                             */
                            if ((target_hit != 0) && ((s32)effect_amount >= (s32)target_actor->hp)) {
                            case 2:
                                apply_secondary = 1;
                            }
                            break;
                        case 11:
                            if (target_hit != 0) {
                                rand_hi_qtr = rand();
                                rand_mid_qtr = rand();
                                rand_lo_qtr = rand();
                                apply_secondary = (s32)hit_chance / 4;
                                apply_secondary = (u32)((((rand_hi_qtr << 0x12) & 0x0C000000) | (rand_mid_qtr << 0xF) | rand_lo_qtr) % 100) < apply_secondary;
                            }
                            break;
                        }
                        if (apply_secondary != 0) {
                            apply_secondary = battle_effect_passes_protection_check(coords.value, target_actor);
                        }
                    }
                    {
                        u8 *publicationByte = &prefix.packet.descriptor.secondary[0];
                        publicationByte += target_idx;
                        /*
                         * Save the protection result for the list before func_0022B06C can
                         * reject the effect byte.
                         */
                        *publicationByte = apply_secondary;
                    }
                    {
                        /*
                         * Primary kind 1 deals damage. The 0x1F result kind instead tells
                         * contact playback which response to run.
                         */
                        if (prefix.packet.descriptor.header[1] == 1) {
                            /* Keep the time store in each real hit arm. The pinned
                             * compiler retains their join during scheduling, then
                             * merges the tails; hoisting the store changes the call
                             * delay slot. */
                            if (target_hit != 0) {
                                func_0022A7B8(target_actor, 0, hit_base_time + prefix.buffer[0], effect_amount,
                                    element_arg, 0);
                                class_change_mode = -1;
                                effect_elem_byte = g_battle_action_table[
                                    battle_effect_id_to_attack_id((u8)effect_id) & 0xFF].bytes[1];
                                /*
                                 * Extra code 3 takes priority for trigger 0, even before
                                 * testing apply_secondary here. Otherwise the mapped
                                 * attack's raw element 10 or 2 selects trigger 1 or 2.
                                 */
                                if (coords.value == 3) {
                                    class_change_mode = 0;
                                } else {
                                    if (effect_elem_byte == 10) {
                                        class_change_mode = 1;
                                    } else if (effect_elem_byte == 2) {
                                        class_change_mode = 2;
                                    }
                                }
                                if (class_change_mode != -1) {
                                    s32 *scan_packet_base;
                                    /* Late index birth preserves its short lifetime. The real
                                     * packet base is initialized before the empty-scan guard
                                     * so GCC 2.7.2 can fill both branch delay slots. */
                                    dup_scan_idx = target_idx;
                                    scan_packet_base = prefix.packet.words;
                                    dup_count = 0;
                                    if (target_idx < prefix.packet.descriptor.count) {
                                        s32 currentWord;
                                        target_word_ptr = (s32 *)((u32)(target_idx * 4) + (u32)scan_packet_base);
                                        currentWord = target_word_ptr[4];
                                        scan_word_ptr = target_word_ptr;
                                        do {
                                            dup_scan_idx += 1;
                                            dup_count += currentWord == scan_word_ptr[4];
                                            scan_word_ptr++;
                                        } while (dup_scan_idx < prefix.packet.descriptor.count);
                                    }
                                    /*
                                     * The scan includes this occurrence. A count of one
                                     * means this is the last appearance of the target.
                                     */
                                    if ((dup_count ^ 1) == 0) {
                                        class_change_id = battle_find_triggered_class_change(target_actor,
                                            class_change_mode);
                                    }
                                }
                                if ((class_change_id != 0) &&
                                    (battle_actor_is_absent_or_has_flag_0(target_actor) == 0) &&
                                    (battle_actor_has_flag_1(target_actor) == 0)) {
                                    /*
                                     * Kind 13 puts the replacement class in the final byte
                                     * where kind 0 carries an extra effect.
                                     */
                                    battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xD,
                                        (s32)effect_amount >> 8, (s32)((u8)effect_amount), element_arg,
                                        g_battle_command_stream->group, (s32)((u8)class_change_id));
                                    battle_roster_change_actor_secondary_class(target_actor, class_change_id);
                                } else {
                                    if (apply_secondary != 0) {
                                        func_0022B06C(target_actor, &coords.value);
                                    }
                                    battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0,
                                        (s32)effect_amount >> 8, ((u8)effect_amount), element_arg,
                                        g_battle_command_stream->group, apply_secondary ? coords.value : 0);
                                }
                                target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            } else {
                                /*
                                 * A failed damage roll still deals half the signed amount
                                 * clamped to [1, 9999]. Even an input of zero becomes one.
                                 */
                                halved_amount = (s32)effect_amount / 2;
                                effect_amount = halved_amount;
                                if (halved_amount <= 0) {
                                    effect_amount = 1;
                                }
                                if ((s32)effect_amount >= 0x2710) {
                                    effect_amount = 0x270F;
                                }
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 1,
                                    (s32)effect_amount >> 8, (s32)((u8)effect_amount), element_arg,
                                    g_battle_command_stream->group, 0);
                                func_0022A7B8(target_actor, 0, hit_base_time + prefix.buffer[0], effect_amount,
                                    element_arg, 0);
                                target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            }
                            if ((battle_actor_is_absent_or_has_flag_0(target_actor) != 0) &&
                                (battle_actor_is_side_zero(source) != 0) &&
                                (battle_actor_secondary_class_is_one(source) == 0)) {
                                alignment_delta = battle_compute_alignment_delta(source, target_actor);
                                if (alignment_delta != 0) {
                                    source->alignment = (u8)(source->alignment + alignment_delta);
                                    battle_command_insert_1_payload_word(0x3F, action_time, source, alignment_delta);
                                }
                            }
                        } else if (prefix.packet.descriptor.header[1] == 2) {
                            /*
                             * Healing ignores the primary roll. Limit HP gain locally but
                             * queue the requested amount. Validate the extra byte even if
                             * its secondary test failed.
                             */
                            target_actor->hp = (u16)(target_actor->hp + battle_actor_limit_hp_gain(target_actor, effect_amount));
                            func_0022B06C(target_actor, &coords.value);
                            battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 2,
                                (s32)effect_amount >> 8, ((u8)effect_amount), element_arg, g_battle_command_stream->group,
                                coords.value);
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                        } else if (prefix.packet.descriptor.header[1] == 8) {
                            if (target_hit != 0) {
                                /*
                                 * Primary kinds 8, 10 and 4 set masks 8, 0x10 and 4 and
                                 * queue results 3, 7 and 4. On failure, existing bits 1
                                 * through 3 select result 15 with extra 0x0D instead of
                                 * result 6.
                                 */
                                target_actor->battle_flags |= 8;
                                if (apply_secondary != 0) {
                                    func_0022B06C(target_actor, &coords.value);
                                }
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 3, 0, 0,
                                    element_arg, g_battle_command_stream->group, apply_secondary ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target_actor) != 0) ||
                                (battle_actor_has_flag_3(target_actor) != 0) ||
                                (battle_actor_has_flag_2(target_actor) != 0)) {
                                /* Retain the real buffer copy before reusing the scalar
                                 * for argument nine; this preserves local allocation. */
                                s32 mode8_extra = prefix.buffer[0];
                                s32 mode8_time = mode8_extra;
                                mode8_extra = 0xD;
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + mode8_time, target_actor, 0xF, 0, 0, element_arg,
                                    g_battle_command_stream->group, mode8_extra);
                            } else {
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0,
                                    element_arg, g_battle_command_stream->group, 0);
                            }
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                        } else if (prefix.packet.descriptor.header[1] == 10) {
                            if (target_hit != 0) {
                                target_actor->battle_flags |= 0x10;
                                /*
                                 * Rebuild stats immediately so later actions use the
                                 * effective penalty.
                                 */
                                func_0021D7CC(target_actor);
                                if (apply_secondary != 0) {
                                    func_0022B06C(target_actor, &coords.value);
                                }
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 7, 0, 0,
                                    element_arg, g_battle_command_stream->group, apply_secondary ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target_actor) != 0) ||
                                (battle_actor_has_flag_3(target_actor) != 0) ||
                                (battle_actor_has_flag_2(target_actor) != 0)) {
                                /* Same real buffer/extra phases as the mode8 arm. */
                                s32 mode10_extra = prefix.buffer[0];
                                s32 mode10_time = mode10_extra;
                                mode10_extra = 0xD;
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + mode10_time, target_actor, 0xF, 0, 0, element_arg,
                                    g_battle_command_stream->group, mode10_extra);
                            } else {
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0,
                                    element_arg, g_battle_command_stream->group, 0);
                            }
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                        } else if (prefix.packet.descriptor.header[1] == 4) {
                            if (target_hit != 0) {
                                target_actor->battle_flags |= 4;
                                if (apply_secondary != 0) {
                                    func_0022B06C(target_actor, &coords.value);
                                }
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 4, 0, 0,
                                    element_arg, g_battle_command_stream->group, apply_secondary ? coords.value : 0);
                            } else if ((battle_actor_has_flag_1(target_actor) != 0) ||
                                (battle_actor_has_flag_3(target_actor) != 0) ||
                                (battle_actor_has_flag_2(target_actor) != 0)) {
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xF, 0, 0,
                                    element_arg, g_battle_command_stream->group, 0xD);
                            } else {
                                /* Keep each default call in its real mode arm. Sharing the call
                                 * in C changes later scratch-register choices in GCC 2.7.2. */
                                battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0,
                                    element_arg, g_battle_command_stream->group, coords.value);
                            }
                            target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                        } else if (prefix.packet.descriptor.header[1] == 3) {
                            if (target_hit != 0) {
                                /*
                                 * Primary kind 3 tries trigger 0 first. Queue kind 14 for a
                                 * replacement or kind 11 for actor bit 1, then query the
                                 * result in either case.
                                 */
                                transform_class = battle_find_triggered_class_change(target_actor, 0);
                                class_change_id = transform_class;
                                if (transform_class != 0) {
                                    battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xE, 0, 0,
                                        element_arg, g_battle_command_stream->group, (s32)((u8)class_change_id));
                                    battle_roster_change_actor_secondary_class(target_actor, class_change_id);
                                } else {
                                    target_actor->battle_flags |= 2;
                                    if (apply_secondary != 0) {
                                        func_0022B06C(target_actor, &coords.value);
                                    }
                                    battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xB, 0, 0,
                                        element_arg, g_battle_command_stream->group, apply_secondary ? coords.value : 0);
                                }
                                target_actor->scheduled_time = (s32)(hit_base_time + prefix.buffer[0]);
                                outcome_flags = battle_write_back_and_query_result_flags();
                                g_battle_scene_context->result_flags = outcome_flags;
                                finish_idx = 0;
                                if (outcome_flags & 0xFFFF) {
                                    do {
                                        finish_actor = battle_roster_lookup_actor(finish_idx);
                                        if (battle_actor_is_absent_or_has_flag_0(finish_actor) == 0) {
                                            finish_actor->actions_used = finish_actor->action_limit;
                                        }
                                        finish_idx += 1;
                                    } while (finish_idx < 0x14);
                                }
                            } else {
                                if ((battle_actor_has_flag_1(target_actor) != 0) ||
                                    (battle_actor_has_flag_3(target_actor) != 0) ||
                                    (battle_actor_has_flag_2(target_actor) != 0)) {
                                    battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 0xF, 0, 0,
                                        element_arg, g_battle_command_stream->group, 0xD);
                                } else {
                                    battle_command_insert_6_payload_words(0x1F, hit_base_time + prefix.buffer[0], target_actor, 6, 0, 0,
                                        element_arg, g_battle_command_stream->group, coords.value);
                                }
                                target_actor->scheduled_time = hit_base_time + prefix.buffer[0];
                            }
                        }
                    }
                    target_end_time = target_actor->scheduled_time;
                    if (max_end_time < target_end_time) {
                        max_end_time = target_end_time;
                    }
                }
            }
            target_idx += 1;
        } while (target_idx < prefix.packet.descriptor.count);
    }

    /*
     * Path 11 targets the source. The secondary amount call uses the target and amount left
     * by the loop, without summing hits. Code 1 damages and code 2 heals.
     */
    if (prefix.packet.descriptor.header[4] == 0xB) {
        if (prefix.packet.descriptor.header[5] == 1) {
            recoil_damage = battle_resolve_single_attack_amount(source, target_actor, 1, effect_amount, 0);
            effect_amount = recoil_damage;
            recoil_base_time = start_time + approach_time;
            battle_command_insert_6_payload_words(0x1F, recoil_base_time + prefix.buffer[0], source, 0, recoil_damage >> 8,
                (s32)((u8)effect_amount), (s32)element_id, g_battle_command_stream->group, 0);
            func_0022A7B8(source, 0, recoil_base_time + prefix.buffer[0], (u32)effect_amount, (s32)element_id, 0);
        } else if (prefix.packet.descriptor.header[5] == 2) {
            recoil_heal = battle_resolve_single_attack_amount(source, target_actor, 1, effect_amount, 0);
            effect_amount = recoil_heal;
            battle_command_insert_6_payload_words(0x1F, start_time + approach_time + prefix.buffer[0], source, 2, recoil_heal >> 8,
                (s32)((u8)effect_amount), (s32)element_id, g_battle_command_stream->group, 0);
            source->hp = (u16)(source->hp + battle_actor_limit_hp_gain(source, effect_amount));
        }
    }
    pair[0] = battle_roster_find_actor_index(source);
    out_list_len = 0;
    start_time -= 1;
    /*
     * Patterns 8, 9 and 10 omit the optional position prefix. Other patterns give that
     * prefix a zero effect flag.
     */
    if (prefix.packet.descriptor.header[8] != 8 && prefix.packet.descriptor.header[8] != 9) {
        if ((prefix.packet.descriptor.header[8] & 0xFF) != 0xA) {
            if (has_target_slot != 0) {
                ids[0] = ((ResolutionObject *)source)->target_actor_index;
                out_list_len = 1;
                effects[0] = 0;
            }
        }
    }
    for (target_idx = 0; target_idx < prefix.packet.descriptor.count; target_idx++) {
        ids[out_list_len] = prefix.packet.descriptor.ids[target_idx];
        effects[out_list_len] = prefix.packet.descriptor.secondary[target_idx];
        out_list_len++;
    }
    effects[out_list_len] = -1;
    ids[out_list_len] = -1;
    pair[1] = -1;
    emit_base_time = start_time + approach_time;
    /*
     * The three terminated lists hold source IDs, target IDs and per target secondary test
     * results.
     */
    battle_command_insert_4_payload_words(0x16, emit_base_time + prefix.buffer[0], 0, effect_id, (s32)&pair[0], (s32)&ids[0], (s32)&effects[0]);
    if ((func_0020BFE4() != 0) && (source->action_kind == 5) && (battle_actor_primary_class_is_135_136_or_161(source) == 0)) {
        return_duration = battle_actor_compute_return_time(source, mid_x, mid_z, (s32)source->world_x, (s32)source->world_z);
        battle_command_insert_3_payload_words(0xA, emit_base_time + anim_duration, source, 0xFF, 0xB, return_duration);
        return_duration += battle_evaluate_playback_length((u8 *)source->primary_children[0] + 0x44, 0xCU, 0);
    }
    impact_time = start_time + approach_time + prefix.buffer[0];
    if (max_end_time < impact_time) {
        max_end_time = impact_time;
    }
    /*
     * Lead is approach plus marker. The active window covers at least the pose duration and
     * any target time beyond impact. Return time is stored separately.
     */
    ((ResolutionObject *)source)->field84 = (s32)(approach_time + prefix.buffer[0]);
    elapsed_window = ((max_end_time - start_time) - approach_time) - prefix.buffer[0];
    ((ResolutionObject *)source)->field88 =
        anim_duration < elapsed_window ? elapsed_window : anim_duration;
    ((ResolutionObject *)source)->field8C = return_duration;
    actor_end_time = start_time + approach_time + prefix.buffer[0] + ((ResolutionObject *)source)->field88;
    source->scheduled_time = actor_end_time;
    /* Reserve 512 units before group end. Strike contact can shorten the encoded waits. */
    next_global_time = actor_end_time + 0x200;
    *out_time = next_global_time;
    end_stream = g_battle_command_stream;
    *(u32 *)&end_stream->field_825[3] = (u32)next_global_time;
    battle_command_insert_1_payload_word(0x20, *out_time, 0, end_stream->group);
    start_time = *out_time;
    if (func_0020BFE4() != 0) {
        for (target_idx = 0; target_idx < excluded_count; target_idx++) {
            rand_hi_excl = rand();
            rand_mid_excl = rand();
            /*
             * Return excluded actors 0 to 5 units after group end, then allow ten more
             * units. This can raise *out_time beyond the stored bound.
             */
            excl_return_time = *out_time + ((((rand_hi_excl << 0x12) & 0x0C000000) | (rand_mid_excl << 0xF) | rand()) % 6);
            battle_command_insert_1_payload_word(0x2F, excl_return_time, prefix.excluded[target_idx], 0xFFU);
            prefix.excluded[target_idx]->scheduled_time = excl_return_time + 0xA;
            excl_end_time = prefix.excluded[target_idx]->scheduled_time;
            if (start_time < excl_end_time) {
                start_time = excl_end_time;
            }
        }
    }
    *out_time = start_time;
    return 1;
}

/* === Recovery and individual turns === */
/*
 * Spend record's turn on a bit 3 recovery attempt. Always return one. Success clears 0x08,
 * records elapsed duration at +0x88 and advances *out_time. Failure leaves the caller's
 * time unchanged.
 */
static s32 func_0022EC08(void *record, s32 *out_time)
{
    s32 time;
    s32 current;
    u32 loaded;
    register u32 cap;
    u32 chance;
    u32 random0;
    u32 random1;
    s32 result;

    time = *out_time;
    current = ((BattleRosterRecord *)record)->scheduled_time;
    if (time < current) {
        time = current;
    }
    if (current < time) {
        current = time;
    }
    loaded = (u32)g_battle_command_stream;
    ((BattleRosterRecord *)record)->scheduled_time = current;
    loaded = *(u32 *)&((BattleCommandStream *)loaded)->field_825[3];
    if (loaded < (u32)current) {
        cap = current;
    } else {
        cap = loaded;
    }
    ((BattleRosterRecord *)record)->scheduled_time = cap;
    battle_command_insert_actor_only(0x1C, cap, record);

    time = ((BattleRosterRecord *)record)->scheduled_time;
    chance = ((BattleRosterRecord *)record)->luck;
    ((BattleRosterRecord *)record)->actions_used += 1;
    random0 = rand();
    random1 = rand();
    /*
     * Three draws produce a residue from 0 to 99. Equality succeeds, so luck 99 always
     * passes this comparison.
     */
    if (chance >= ((((random0 << 18) & 0x0C000000U) |
                    (random1 << 15) | (u32)rand()) % 100U)) {
        battle_command_insert_1_payload_word(0x1B, time, record, 0xFF);
        ((BattleRosterRecord *)record)->battle_flags &= ~8;
        time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x21, 0);
        /* Bit 2 takes precedence over bit 4 when resuming a remaining status. */
        if (battle_actor_has_flag_2(record) != 0) {
            battle_command_insert_1_payload_word(0x25, time, record, 0xFF);
            time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x22, 0);
        } else if (battle_actor_has_flag_4(record) != 0) {
            battle_command_insert_1_payload_word(0x27, time, record, 0xFF);
        }
        current = ((BattleRosterRecord *)record)->scheduled_time;
        result = 1;
        ((ResolutionObject *)record)->field84 = 0;
        ((ResolutionObject *)record)->field8C = 0;
        ((BattleRosterRecord *)record)->scheduled_time = time;
        ((ResolutionObject *)record)->field88 = time - current;
        *out_time = time;
        return result;
    }
    return 1;
}

/*
 * Spend record's turn on a bit 2 recovery attempt and return one either way. If the residue
 * is at most luck, clear 0x04 and advance *out_time by selector 0x23 from the scheduled
 * start. This path leaves +0x88 alone.
 */
static s32 func_0022EDD4(void *record, s32 *out_time)
{
    s32 time;
    s32 current;
    u32 loaded;
    register u32 cap;
    u32 chance;
    u32 random0;
    u32 random1;
    s32 result;

    time = *out_time;
    current = ((BattleRosterRecord *)record)->scheduled_time;
    if (time < current) {
        time = current;
    }
    if (current < time) {
        current = time;
    }
    loaded = (u32)g_battle_command_stream;
    ((BattleRosterRecord *)record)->scheduled_time = current;
    loaded = *(u32 *)&((BattleCommandStream *)loaded)->field_825[3];
    if (loaded < (u32)current) {
        cap = current;
    } else {
        cap = loaded;
    }
    ((BattleRosterRecord *)record)->scheduled_time = cap;
    battle_command_insert_actor_only(0x1C, cap, record);

    time = ((BattleRosterRecord *)record)->scheduled_time;
    chance = ((BattleRosterRecord *)record)->luck;
    ((BattleRosterRecord *)record)->actions_used += 1;
    random0 = rand();
    random1 = rand();
    if (chance >= ((((random0 << 18) & 0x0C000000U) |
                    (random1 << 15) | (u32)rand()) % 100U)) {
        battle_command_insert_1_payload_word(0x26, time, record, 0xFF);
        ((BattleRosterRecord *)record)->battle_flags &= ~4;
        time += battle_evaluate_playback_length((u8 *)((BattleRosterRecord *)record)->primary_children[0] + 0x44, 0x23, 0);
        if (battle_actor_has_flag_4(record) != 0) {
            battle_command_insert_1_payload_word(0x27, time, record, 0xFF);
        }
        result = 1;
        ((BattleRosterRecord *)record)->scheduled_time = time;
        *out_time = time;
        return result;
    }
    return 1;
}

/*
 * Select the class attack for the actor's formation rank. Store its kind and ID on record.
 * Only categories 3 through 5 enter the remapping path and receive a mapped effect ID at
 * +0x80. Others store -1 there.
 */
void func_0022EF50(void *record)
{
    BattleRosterRecord *actor = record;
    u8 selected_code;
    s32 score_5d;
    s32 initial_code;
    void *other_record;
    s32 score_49;
    s32 score_39;
    s32 score_41;
    s32 score_51;
    s32 kind_range;
    s32 kind;
    s8 selected_kind;
    u32 table_index;
    u8 initial_selection;
    u8 special_selection;
    u8 chosen_code;
    u8 table_code;

    initial_selection = class_get_row_attack_id(
        actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low,
        battle_formation_row_to_rank(actor->formation_row) & 0xFF);
    selected_code = initial_selection;
    kind = attack_get_category(initial_selection & 0xFF);
    /* Secondary class 0xA4 cycles through three rank choices using the shared byte. */
    if (actor->secondary_class_id.word == 0xA4) {
        special_selection = class_get_row_attack_id(
            actor->primary_class_id.bytes.low, 0xA4U, (D_801CE8F8 % 3) & 0xFF);
        selected_code = special_selection;
        kind = attack_get_category(special_selection & 0xFF);
    }
    kind_range = kind - 3;
    if (((u32)(kind_range & 0xFF) < 2U) | ((kind & 0xFF) == 5)) {
        initial_code = selected_code;
        /*
         * Actions 0x31 and 0x32 force kind 3. Use 0x39 if the search starting at the rear row
         * finds no target.
         */
        switch ((u32)(initial_code - 0x31)) {
        case 0:
        case 1:
            ((BattleRosterRecord *)record)->action_kind = 3;
            other_record = battle_roster_lookup_actor(battle_select_rear_row_first_target_index(record));
            selected_code = 0x39;
            if (other_record != 0) {
                /*
                 * Score five candidate IDs on the same actor and target. Flag 2 forces the
                 * amount variation factor to 1.
                 */
                ((BattleRosterRecord *)record)->action_id = 0x39;
                score_39 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);
                ((BattleRosterRecord *)record)->action_id = 0x41;
                score_41 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);
                ((BattleRosterRecord *)record)->action_id = 0x49;
                score_49 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);
                ((BattleRosterRecord *)record)->action_id = 0x51;
                score_51 = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);
                ((BattleRosterRecord *)record)->action_id = 0x5D;
                score_5d = battle_resolve_single_attack_amount(record, other_record, 0, 0, 2);
                /*
                 * Keep the largest score. Ties prefer 0x39, 0x41, 0x49, 0x51 and 0x5D in that
                 * order.
                 */
                if (((score_39 >= score_41) & (score_39 >= score_49)) &&
                    ((score_39 >= score_51) & (score_39 >= score_5d))) {
                    selected_code = 0x39;
                } else {
                    if (((score_41 >= score_49) & (score_41 >= score_51)) && score_41 >= score_5d) {
                        chosen_code = 0x41;
                    } else if ((score_49 >= score_51) & (score_49 >= score_5d)) {
                        chosen_code = 0x49;
                    } else {
                        if (score_51 >= score_5d) {
                            /* Publishing directly in these final two arms preserves the
                             * retail branch. Joining them through chosen_code lets the
                             * pinned compiler replace it with arithmetic selection. */
                            selected_code = 0x51;
                        } else {
                            selected_code = 0x5D;
                        }
                        break;
                    }
                    selected_code = chosen_code;
                }
            }
            break;
        default:
            initial_code &= 0xFF;
            if (initial_code == 0x91) {
                /*
                 * Action 0x91 becomes kind 4 with ID 0x92 plus weapon element for elements 1
                 * through 6, or 0x92 otherwise.
                 */
                table_index = equipment_get_element(battle_actor_find_weapon(record) & 0xFFFF) & 0xFF;
                switch (table_index) {
                case 1:
                    table_code = 0x93;
                    break;
                case 2:
                    table_code = 0x94;
                    break;
                case 3:
                    table_code = 0x95;
                    break;
                case 4:
                    table_code = 0x96;
                    break;
                case 5:
                    table_code = 0x97;
                    break;
                case 6:
                    table_code = 0x98;
                    break;
                default:
                case 0:
                    table_code = 0x92;
                    break;
                }
                selected_code = table_code;
                selected_kind = 4;
            } else {
                /* This lookup can change the selected ID as well as the category. */
                selected_kind = attack_resolve_effective_category(
                    &selected_code, actor->primary_class_id.bytes.low,
                    actor->secondary_class_id.bytes.low, initial_code,
                    (s32)actor->element,
                    (s32)actor->equipment_slot_0,
                    (s32)actor->equipment_slot_1,
                    (s32)actor->equipment_slot_2,
                    (s32)actor->equipment_slot_3);
            }
            ((BattleRosterRecord *)record)->action_kind = selected_kind;
        }
        *(s32 *)((u8 *)record + 0x7C) = (s32)selected_code;
        /* Retail reloads this byte at the common publication tail. The local
         * volatile read preserves that observed load instead of reusing its value. */
        ((ResolutionObject *)record)->field80 =
            (s32)(battle_attack_id_to_effect_id(*(volatile u8 *)&selected_code) & 0xFF);
        return;
    }
    ((BattleRosterRecord *)record)->action_kind = kind;
    kind_range = selected_code;
    ((ResolutionObject *)record)->field80 = -1;
    ((BattleRosterRecord *)record)->action_id = kind_range;
}

/*
 * Resolve one actor using *out_time as the shared schedule. Null and exhausted actors
 * return zero without spending an action. A blocked actor or one on the wrong pass can
 * spend a turn and still return zero. Recovery and persuasion return one. Other turns
 * return the attack handler's result.
 */
static s32 battle_actor_resolve_turn(void *record, s32 *out_time)
{
    s32 count, limit, current, requested, flags, scan_index, predicate, result;
    s32 final_count, final_time;
    s32 scan_current, scan_requested, initial_count, return_time;
    BattleSceneContext *return_global;
    u32 early_loaded, middle_loaded, scan_loaded;
    register u32 cap;
    register u32 scan_cap;
    u8 mode;
    BattleCommandStream *global;
    BattleCommandStream *owner;
    BattleRosterRecord *entry;

    if (record == 0) {
        return 0;
    }
    initial_count = ((BattleRosterRecord *)record)->actions_used;
    limit = ((BattleRosterRecord *)record)->action_limit;
    ((ResolutionObject *)record)->field8C = 0;
    ((ResolutionObject *)record)->field88 = 0;
    ((ResolutionObject *)record)->field84 = 0;
    if (initial_count >= limit) {
        return 0;
    }

    global = g_battle_command_stream;
    /*
     * Allocate a wait tag before testing bits 0 and 1. Either bit spends the turn at the
     * latest of the actor time, requested time and stream bound.
     */
    global->wait++;
    if (battle_actor_is_absent_or_has_flag_0(record) != 0 || battle_actor_has_flag_1(record) != 0) {
        current = ((BattleRosterRecord *)record)->scheduled_time;
        requested = *out_time;
        if (current < requested) current = requested;
        early_loaded = (u32)g_battle_command_stream;
        ((BattleRosterRecord *)record)->scheduled_time = current;
        early_loaded = *(u32 *)(((BattleCommandStream *)early_loaded)->field_825 + 3);
        if (early_loaded < (u32)current) cap = current;
        else cap = early_loaded;
        ((BattleRosterRecord *)record)->scheduled_time = cap;
        battle_command_insert_actor_only(0x1C, cap, record);
        count = ((BattleRosterRecord *)record)->actions_used;
        return_time = ((BattleRosterRecord *)record)->scheduled_time;
        result = 0;
        count++;
        ((BattleRosterRecord *)record)->actions_used = count;
        *out_time = return_time;
        return result;
    }
    flags = ((BattleRosterRecord *)record)->battle_flags;
    /* Recovery takes priority over the pass check, with bit 3 tested first. */
    if (flags & 8) return func_0022EC08(record, out_time);
    if (flags & 4) return func_0022EDD4(record, out_time);

    owner = g_battle_command_stream;
    count = ((BattleRosterRecord *)record)->actions_used;
    if (count != (s32)owner->word_00 || ((BattleRosterRecord *)record)->action_limit < count) {
        current = ((BattleRosterRecord *)record)->scheduled_time;
        requested = *out_time;
        if (current < requested) current = requested;
        ((BattleRosterRecord *)record)->scheduled_time = current;
        middle_loaded = *(u32 *)(owner->field_825 + 3);
        if (middle_loaded < (u32)current) cap = current;
        else cap = middle_loaded;
        ((BattleRosterRecord *)record)->scheduled_time = cap;
        battle_command_insert_actor_only(0x1C, cap, record);
        count = ((BattleRosterRecord *)record)->actions_used;
        return_time = ((BattleRosterRecord *)record)->scheduled_time;
        result = 0;
        count++;
        ((BattleRosterRecord *)record)->actions_used = count;
        *out_time = return_time;
        return result;
    }
    /*
     * The persuasion trigger compares integer HP percent to a class threshold. Mark the
     * request at +0x6088 and exhaust actions here. The outcome is decided elsewhere.
     */
    if (battle_actor_can_trigger_persuasion(record) != 0) {
        scan_index = 0;
        do {
            entry = battle_roster_lookup_actor(scan_index);
            predicate = battle_actor_is_absent_or_has_flag_0(entry);
            scan_index++;
            if (predicate == 0) entry->actions_used = entry->action_limit;
        } while (scan_index < 20);
        scan_current = ((BattleRosterRecord *)record)->scheduled_time;
        scan_requested = *out_time;
        if (scan_current < scan_requested) scan_current = scan_requested;
        scan_loaded = (u32)g_battle_command_stream;
        ((BattleRosterRecord *)record)->scheduled_time = scan_current;
        scan_loaded = *(u32 *)(((BattleCommandStream *)scan_loaded)->field_825 + 3);
        if (scan_loaded < (u32)scan_current) scan_cap = scan_current;
        else scan_cap = scan_loaded;
        ((BattleRosterRecord *)record)->scheduled_time = scan_cap;
        battle_command_insert_actor_only(0x1C, scan_cap, record);
        final_count = ((BattleRosterRecord *)record)->actions_used;
        final_time = ((BattleRosterRecord *)record)->scheduled_time;
        /* The triggering actor spends one more action after being set to its limit. */
        final_count++;
        ((BattleRosterRecord *)record)->actions_used = final_count;
        *out_time = final_time;
        return_global = g_battle_scene_context;
        result = 1;
        return_global->field_6088 = 1;
        return result;
    }
    /* Advance class 0xA4's counter before selecting its row attack. */
    if (((BattleRosterRecord *)record)->secondary_class_id.word == 0xA4) D_801CE8F8++;
    func_0022EF50(record);
    mode = ((BattleRosterRecord *)record)->action_kind;
    if (mode == 0) {
        if (battle_actor_secondary_class_is_10_25_or_123(record) != 0) result = func_0022C78C(record, out_time);
        else result = battle_actor_resolve_approach_attack(record, out_time);
    } else if (mode == 1) result = func_0022BFF8(record, out_time);
    else result = func_0022D14C(record, out_time);
    if (result != 0) return result;
    /* Clear the stored target only on this failed dispatch path. */
    ((ResolutionObject *)record)->target_actor_index = -1;
    return 0;
}

/* === Combined row actions === */
/*
 * Try to resolve input as one combined attack. Return one after scheduling the group or if
 * an excluded actor ends combat first. Return zero to let the caller try individual turns.
 * An empty expansion can already have spent the selected actors' turns and advanced
 * *outTime.
 */
int battle_try_resolve_combined_row_attack(BattleResolutionRecord *input, int *outTime)
{
    ResolutionScratch local;
    ResolutionObject *excluded;
    ResolutionObject *first_actor;
    ResolutionObject *object;
    ResolutionObject *resolved_actor;
    ResolutionDescriptor *repeatedDescriptor;
    const SquadRecord *initial;
    ResolutionRecord *recordPointer;
    int rawResultWord;
    int objectTime;
    int contextZero;
    int contextSelected;
    u32 i;
    int compactCount;
    int deletionIndex;
    int repeatedIndex;
    int transferIndex;
    int outputCount;
    int k;
    int copyWord;
    int idOffset;
    int producer;
    u32 survivors;
    int side;
    u32 selectedCount;
    u8 rawResult;
    int duration;
    int maximum;
    int time;
    int identifier;
    int quotientWork;
    int descriptorId;
    int initialThreshold;
    int threshold;
    int quarterWorking;
    int value;
    int halfAddress;
    int primary;
    int secondary;
    int mode;
    int repeated;
    StateBlock *source;
    StateBlock *sourceEnd;
    StateBlock *destination;
    u8 narrowed;
    u8 rawInput;
    u8 suppress;
    int special;
    int action;
    int actionResult;
    u32 first;
    u32 second;
    u32 third;
    u32 mix;
    u32 mainMix;
    u32 mainFirst;
    u32 mainSecond;
    u32 rerollFirst;
    u32 rerollSecond;
    u32 rerollThird;
    u32 rerollMix;
    u32 halfFirst;
    u32 halfSecond;
    u32 halfMix;

    local.selectedList = D_801F6C74;
    bzero(local.tail.words, 0x18);
    excluded = 0;
    suppress = 0;
    maximum = 0;
    /*
     * Read the first slot's squad unity from its side's source. The gate accepts a roll
     * equal to unity, so zero still admits residue zero.
     */
    if (battle_actor_is_side_zero((ResolutionObject *)input->actors[0]) != 0)
        initial = &g_squad_records[g_battle_side0_source.squad_index];
    else
        initial = &g_squad_records[g_battle_side1_source.squad_index];
    identifier = (int)func_00022e60();
    /* The real quotient and later guard share one work word. This keeps
     * KMC's guard promotion in the retail register without an extra move. */
    quotientWork = identifier / 100;
    identifier -= quotientWork * 100;
    if (initial->field_0C < identifier)
        return 0;

    survivors = 0;
    selectedCount = 0;
    /*
     * Count actors with low four flags clear and an action on this pass. Only kind 3 with
     * raw element below 7 enters the candidate list.
     */
    for (i = 0; i < 3; ++i) {
        first_actor = (ResolutionObject *)input->actors[i];
        if (battle_actor_is_absent_or_has_flag_0(first_actor) != 0 || battle_actor_has_flag_1(first_actor) != 0 ||
            battle_actor_has_flag_3(first_actor) != 0 || battle_actor_has_flag_2(first_actor) != 0)
            continue;
        if (first_actor->actions_used != (int)g_battle_command_stream->word_00 ||
            first_actor->actions_used >= first_actor->action_limit)
            continue;
        func_0022EF50(first_actor);
        ++survivors;
        if (first_actor->action_kind != 3) {
            excluded = first_actor;
        } else {
            local.raw[selectedCount] = g_battle_action_table[first_actor->action_id].bytes[1];
            if (local.raw[selectedCount] >= 7) {
                excluded = first_actor;
            } else {
                /*
                 * Effects 32 through 35 and 103 select by recoverable HP ratio. Others use
                 * a rear row first search.
                 */
                if (battle_effect_id_is_32_to_35_or_103(first_actor->field80) != 0)
                    first_actor->target_actor_index = battle_select_target_by_recoverable_hp_ratio(first_actor);
                else
                    first_actor->target_actor_index = battle_select_rear_row_first_target_index((BattleRosterRecord *)first_actor);
                local.selectedList.values[selectedCount++] = first_actor;
            }
        }
    }
    if (selectedCount < 2)
        return 0;
    if (battle_actor_get_targeting_tactic(local.selectedList.values[0]) == 1)
        return 0;
    /*
     * A pair must agree. For three candidates retain the matching pair if exactly two
     * agree. Three distinct target IDs fall through with all three still selected.
     */
    if (selectedCount == 2) {
        if (local.selectedList.values[0]->target_actor_index != local.selectedList.values[1]->target_actor_index)
            return 0;
    } else {
        if (local.selectedList.values[0]->target_actor_index == local.selectedList.values[1]->target_actor_index) {
            if (local.selectedList.values[0]->target_actor_index != local.selectedList.values[2]->target_actor_index) {
                excluded = local.selectedList.values[2];
                selectedCount = 2;
            }
        } else if (local.selectedList.values[0]->target_actor_index == local.selectedList.values[2]->target_actor_index) {
            excluded = local.selectedList.values[1];
            selectedCount = 2;
            local.selectedList.values[1] = local.selectedList.values[2];
        } else if (local.selectedList.values[1]->target_actor_index == local.selectedList.values[2]->target_actor_index &&
                   local.selectedList.values[0]->target_actor_index != local.selectedList.values[2]->target_actor_index) {
            excluded = local.selectedList.values[0];
            selectedCount = 2;
            local.selectedList.values[0] = local.selectedList.values[1];
            local.selectedList.values[1] = local.selectedList.values[2];
        }
    }
    for (i = 0; i < selectedCount; ++i) {
        /* This body-local base preserves separate record/list induction. */
        ResolutionRecord *recordBase = local.records;
        recordBase[i].bytes[0] = local.selectedList.values[i]->field80;
    }
    recordPointer = local.records;
    /*
     * The lookup filters by kind and group, marks chosen records at byte 3 and supplies a
     * pattern. Code 0xFF means the combination failed.
     */
    rawResult = battle_resolve_combined_action_code(recordPointer, selectedCount, &local.tail.fields.mode);
    quotientWork = rawResult;
    if (quotientWork == 0xFF)
        return 0;
    rawInput = battle_effect_id_to_attack_id(quotientWork);
    /*
     * Resolve an excluded or unmarked actor before the combined attack. Its turn can end
     * the battle.
     */
    if (selectedCount == 2 && survivors == 3) {
        battle_actor_resolve_turn(excluded, outTime);
        if (battle_roster_should_stop_actions() != 0)
            return 1;
    } else if (selectedCount == 3 && survivors == 3) {
        local.tail.fields.temporaryList = D_801F6C74;
        compactCount = 0;
        for (i = 0; i < 3; ++i) {
            if ((recordPointer[i].bytes[3] & 1) != 0)
                local.tail.fields.temporaryList.values[compactCount++] = local.selectedList.values[i];
            else {
                battle_actor_resolve_turn(local.selectedList.values[i], outTime);
                if (battle_roster_should_stop_actions() != 0)
                    return 1;
            }
        }
        selectedCount = compactCount;
        bcopy(local.tail.fields.temporaryList.values, local.selectedList.values, 12);
    }
    for (i = 0; i < selectedCount; ++i) {
        local.raw[i] = g_battle_action_table[local.selectedList.values[i]->action_id].bytes[1];
        if (local.raw[i] == 8)
            local.raw[i] = battle_actor_resolve_equipment_element(local.selectedList.values[i]);
    }
    bzero(&local.descriptor, 0x80);
    rawResultWord = rawResult;
    /*
     * Copy action bytes 2 through 9 into header slots 0 through 7. Slot 8 holds the pattern
     * separately.
     */
    local.descriptor.header[0] = g_battle_action_table[rawInput].bytes[2];
    local.descriptor.header[1] = g_battle_action_table[rawInput].bytes[3];
    local.descriptor.header[2] = g_battle_action_table[rawInput].bytes[4];
    local.descriptor.header[3] = g_battle_action_table[rawInput].bytes[5];
    local.descriptor.header[4] = g_battle_action_table[rawInput].bytes[6];
    local.descriptor.header[5] = g_battle_action_table[rawInput].bytes[7];
    local.descriptor.header[6] = g_battle_action_table[rawInput].bytes[8];
    local.descriptor.header[7] = g_battle_action_table[rawInput].bytes[9];
    /* The recoverable HP search inverts the side argument used for the other patterns. */
    if (battle_effect_id_is_32_to_35_or_103(rawResultWord) != 0) {
        producer = battle_select_target_by_recoverable_hp_ratio(local.selectedList.values[0]);
        side = battle_actor_is_side_zero(local.selectedList.values[0]) == 0;
        producer = battle_choose_best_pattern_target(producer, local.tail.fields.mode, side, rawResultWord);
    } else {
        producer = battle_select_rear_row_first_target_index((BattleRosterRecord *)local.selectedList.values[0]);
        side = battle_actor_is_side_zero(local.selectedList.values[0]);
        producer = battle_choose_best_pattern_target(producer, local.tail.fields.mode, side, rawResultWord);
    }
    local.descriptor.header[8] = local.tail.fields.mode;
    battle_expand_target_pattern(&local.descriptor, local.tail.fields.mode, producer);
    /*
     * With no targets, allocate a wait tag and spend an action per contributor. No strike
     * group follows.
     */
    if (local.descriptor.count == 0) {
        for (i = 0; i < selectedCount; ++i) {
            g_battle_command_stream->wait++;
            first_actor = local.selectedList.values[i];
            {
                int incomingTime;
                int zeroWork;
                zeroWork = first_actor->scheduled_time;
                incomingTime = *outTime;
                if (zeroWork < incomingTime)
                    zeroWork = incomingTime;
                first_actor->scheduled_time = zeroWork;
                contextZero = *(int *)&g_battle_command_stream->field_825[3];
                {
                    int publication = contextZero;
                    if ((u32)contextZero < (u32)zeroWork)
                        publication = zeroWork;
                    first_actor->scheduled_time = publication;
                    battle_command_insert_actor_only(0x1C, publication, first_actor);
                }
            }
            first_actor->actions_used++;
            contextZero = first_actor->scheduled_time;
            objectTime = contextZero;
            *outTime = objectTime;
        }
        return 0;
    }
    /*
     * The amount calculation always receives three slots. Reducing three candidates to a
     * pair above changes the count but leaves slot 2 populated.
     */
    battle_evaluate_combined_attack_amounts(&local.descriptor, (BattleRosterRecord *)local.selectedList.values[0],
        (BattleRosterRecord *)local.selectedList.values[1], (BattleRosterRecord *)local.selectedList.values[2]);
    narrowed = func_0025FD00((u16)rawResult);
    source = (StateBlock *)(local.selectedList.values[0]->primary_children[0] + 0x44);
    destination = local.copiedState.blocks;
    sourceEnd = (StateBlock *)(local.selectedList.values[0]->primary_children[0] + 0x94);
    do {
        *destination++ = *source++;
    } while (source != sourceEnd);
    func_001F0E64(&local.copiedState.record,
        battle_art_get_action_pose_selector(local.selectedList.values[0]->primary_class_id, local.selectedList.values[0]->secondary_class_id,
                      local.selectedList.values[0]->action_id, 0) & 0xFF);
    /*
     * Use the first contributor's duration and first marker for everyone, or 10 and 5 with
     * movement off.
     */
    duration = func_001F197C(local.selectedList.values[0], &local.copiedState.evaluator, local.tail.words);
    if (func_0020BFE4() == 0) {
        duration = 10;
        local.tail.words[0] = 5;
    }
    /*
     * Work back from the requested marker, then raise the start to every participant and
     * target time.
     */
    time = *outTime - local.tail.words[0];
    for (i = 0; i < selectedCount; ++i)
        if (time < local.selectedList.values[i]->scheduled_time)
            time = local.selectedList.values[i]->scheduled_time;
    for (i = 0; i < local.descriptor.count; ++i) {
        descriptorId = local.descriptor.ids[i];
        if (descriptorId < 20)
            resolved_actor = battle_roster_lookup_actor(descriptorId);
        else {
            battle_target_to_formation_pos(descriptorId, &local.tail.fields.out0, &local.tail.fields.out1);
            resolved_actor = battle_roster_find_actor_at_position(local.tail.fields.out0, local.tail.fields.out1);
        }
        if (time < resolved_actor->scheduled_time)
            time = resolved_actor->scheduled_time;
    }
    /*
     * One wait tag covers the whole group. Each participant still spends an action and
     * sends its own row attack and element.
     */
    g_battle_command_stream->wait++;
    for (i = 0; i < selectedCount; ++i) {
        action = (u8)class_get_row_attack_id(((u8 *)&local.selectedList.values[i]->primary_class_id)[3],
                              ((u8 *)&local.selectedList.values[i]->secondary_class_id)[3],
                              battle_formation_row_to_rank(local.selectedList.values[i]->formation_row) & 0xFF);
        actionResult = battle_art_get_action_pose_selector(local.selectedList.values[i]->primary_class_id,
                                    local.selectedList.values[i]->secondary_class_id, action, 0) & 0xFF;
        first_actor = local.selectedList.values[i];
        objectTime = first_actor->scheduled_time;
        if (objectTime < time)
            objectTime = time;
        first_actor->scheduled_time = objectTime;
        contextSelected = *(int *)&g_battle_command_stream->field_825[3];
        {
            int publication = contextSelected;
            if ((u32)contextSelected < (u32)objectTime)
                publication = objectTime;
            first_actor->scheduled_time = publication;
            battle_command_insert_actor_only(0x1C, publication, first_actor);
        }
        first_actor->actions_used++;
        contextSelected = first_actor->scheduled_time;
        time = contextSelected;
        local.tail.fields.selectedTimes[i] = time;
        if (func_0020BFE4() != 0)
            battle_command_insert_4_payload_words(0xB, time, local.selectedList.values[i], 0xFF, action, rawResult, actionResult);
        else
            battle_command_insert_4_payload_words(0xB, time, local.selectedList.values[i], 0, action, rawResult, 0);
        battle_command_insert_1_payload_word(0x3E, time, local.selectedList.values[i], local.raw[i]);
    }
    g_battle_command_stream->group++;
    /* Delay all 0x1F results by one relative to the 0x16 lists below. */
    ++time;
    if (local.descriptor.header[8] != 8 && local.descriptor.header[8] != 9 &&
        local.descriptor.header[8] != 10) {
        /*
         * Despite its name, suppress requests a position prefix. IDs from 47 up qualify
         * directly. IDs 20 to 46 need an empty position or a defeated occupant.
         */
        if (producer >= 47)
            suppress = 1;
        else if (producer >= 20) {
            battle_target_to_formation_pos(producer, &local.tail.fields.out2, &local.tail.fields.out3);
            first_actor = battle_roster_find_actor_at_position(local.tail.fields.out2, local.tail.fields.out3);
            if (battle_actor_is_absent_or_has_flag_0(first_actor) != 0)
                suppress = 1;
        }
    }
    for (i = 0; i < local.descriptor.count; ++i) {
        special = 0;
        idOffset = i * 4;
        /* The actual ID address, then the later secondary result, share a word. */
        secondary = idOffset + (int)&local;
        object = battle_roster_lookup_actor(((int *)secondary)[14]);
        if (object == 0)
            continue;
        /*
         * Remove a defeated target and retry the shifted entry. Null lookups above leave
         * the list intact.
         */
        if (battle_actor_is_absent_or_has_flag_0(object) != 0) {
            deletionIndex = i;
            if (deletionIndex < local.descriptor.count - 1) {
                copyWord = secondary;
                do {
                    ((int *)copyWord)[14] = local.descriptor.ids[deletionIndex + 1];
                    local.descriptor.halfwords[deletionIndex] = local.descriptor.halfwords[deletionIndex + 1];
                    local.descriptor.bytes[deletionIndex] = local.descriptor.bytes[deletionIndex + 1];
                    local.descriptor.values[deletionIndex] = local.descriptor.values[deletionIndex + 1];
                    ++deletionIndex;
                    copyWord += 4;
                } while (deletionIndex < local.descriptor.count - 1);
            }
            --i;
            --local.descriptor.count;
            continue;
        }
        initialThreshold = battle_compute_evasion_power((BattleRosterRecord *)object);
        /* The real halfword address stays live through the three random calls. */
        halfAddress = i * 2;
        halfAddress += (int)&local;
        /*
         * Use the first actor with the packet's evaluated accuracy numerator and this
         * target's evasion.
         */
        threshold = battle_compute_hit_chance((BattleRosterRecord *)local.selectedList.values[0],
            (BattleRosterRecord *)object,
                                  ((u16 *)halfAddress)[48],  initialThreshold);
        mainFirst = rand();
        mainSecond = rand();
        third = rand();
        mainMix = ((mainFirst << 18) & 0x0C000000U) | (mainSecond << 15) | third;
        value = ((s16 *)halfAddress)[68];
        primary = (u32)threshold > (mainMix % 100U);
        /*
         * Test 9 clears both amount and hit for classes 45 through 48. Test 8 replaces the
         * original roll with a fresh roll against three quarters of the threshold.
         */
        if (local.descriptor.header[3] == 9) {
            if (battle_actor_secondary_class_is_45_to_48(object) != 0) {
                value = 0;
                primary = 0;
            }
        } else if (local.descriptor.header[3] == 8) {
            rerollFirst = rand();
            rerollSecond = rand();
            rerollThird = rand();
            primary = threshold * 3 / 4;
            rerollMix = ((rerollFirst << 18) & 0x0C000000U) | (rerollSecond << 15) | rerollThird;
            primary = (u32)primary > (rerollMix % 100U);
        }
        if (primary != 0)
            primary = battle_effect_passes_protection_check(local.descriptor.header[1], object);
        local.descriptor.primary[i] = primary;
        secondary = 0;
        local.tail.fields.modifier = 0;
        if (local.descriptor.header[4] == 8) {
            local.tail.fields.modifier = local.descriptor.header[5];
            /*
             * Test 2 needs no hit. Tests 4 and 11 reroll at half or quarter chance after a
             * hit. Test 5 copies the hit and 6 also requires lethal damage. Protection
             * still applies.
             */
            switch (local.descriptor.header[7]) {
            case 4:
                if (primary != 0) {
                    halfFirst = rand();
                    halfSecond = rand();
                    third = rand();
                    secondary = threshold / 2;
                    halfMix = ((halfFirst << 18) & 0x0C000000U) | (halfSecond << 15) | third;
                    secondary = (u32)secondary > (halfMix % 100U);
                }
                break;
            case 5:
                secondary = primary;
                break;
            case 6:
                if (primary != 0 && value >= object->hp)
                    secondary = 1;
                break;
            case 2:
                secondary = 1;
                break;
            case 11:
                if (primary != 0) {
                    quarterWorking = threshold;
                    first = rand();
                    second = rand();
                    third = rand();
                    secondary = quarterWorking / 4;
                    mix = ((first << 18) & 0x0C000000U) | (second << 15) | third;
                    secondary = (u32)secondary > (mix % 100U);
                }
                break;
            default:
                break;
            }
            if (secondary != 0)
                secondary = battle_effect_passes_protection_check(local.tail.fields.modifier, object);
        }
        local.descriptor.secondary[i] = secondary;
        if (local.descriptor.header[1] == 1) {
            if (primary != 0) {
                func_0022A7B8(object, 0, time + local.tail.words[0], value, narrowed, 0);
                mode = -1;
                /*
                 * Raw combined element 10 requests trigger 1 and element 2 requests trigger
                 * 2. Only the final occurrence of this target can change class.
                 */
                if (g_battle_action_table[rawInput].bytes[1] == 10)
                    mode = 1;
                else if (g_battle_action_table[rawInput].bytes[1] == 2)
                    mode = 2;
                if (mode != -1) {
                    repeatedDescriptor = &local.descriptor;
                    /* The real counter initialization follows the index here
                     * to preserve KMC scheduling before delay-slot filling. */
                    for (repeatedIndex = i, repeated = 0; repeatedIndex < local.descriptor.count; ++repeatedIndex)
                        repeated += repeatedDescriptor->ids[i] == repeatedDescriptor->ids[repeatedIndex];
                    if ((repeated ^ 1) == 0)
                        special = battle_find_triggered_class_change((BattleRosterRecord *)object,  mode);
                }
                if (special != 0 && battle_actor_is_absent_or_has_flag_0(object) == 0 &&
                    battle_actor_has_flag_1(object) == 0) {
                    battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 13,
                        value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group, (u8)special);
                    battle_roster_change_actor_secondary_class(object, special);
                } else {
                    if (secondary != 0)
                        func_0022B06C(object, &local.tail.fields.modifier);
                    else
                        local.tail.fields.modifier = 0;
                    battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 0,
                        value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group,
                        local.tail.fields.modifier);
                    object->scheduled_time = time + local.tail.words[0];
                }
            } else {
                /*
                 * Failed damage checks still apply half the amount, truncated and clamped
                 * to [1, 9999].
                 */
                value /= 2;
                if (value <= 0)
                    value = 1;
                if (value >= 10000)
                    value = 9999;
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 1,
                    value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group, 0);
                func_0022A7B8(object, 0, time + local.tail.words[0], value, narrowed, 0);
                object->scheduled_time = time + local.tail.words[0];
            }
            if (battle_actor_is_absent_or_has_flag_0(object) != 0 &&
                battle_actor_is_side_zero(local.selectedList.values[0]) != 0) {
                /*
                 * Evaluate alignment separately for each participant and queue each delta
                 * at that actor's start time.
                 */
                for (transferIndex = 0; transferIndex < selectedCount; ++transferIndex) {
                    k = battle_compute_alignment_delta((BattleRosterRecord *)local.selectedList.values[transferIndex],
                        (BattleRosterRecord *)object);
                    if (k != 0) {
                        local.selectedList.values[transferIndex]->alignment += k;
                        battle_command_insert_1_payload_word(0x3F, local.tail.fields.selectedTimes[transferIndex],
                            local.selectedList.values[transferIndex], k);
                    }
                }
            }
        } else if (local.descriptor.header[1] == 2) {
            /*
             * Healing ignores the primary roll but only a successful secondary test can
             * apply the extra effect here.
             */
            k = battle_actor_limit_hp_gain(object, value);
            object->hp += k;
            if (secondary != 0)
                func_0022B06C(object, &local.tail.fields.modifier);
            else
                local.tail.fields.modifier = 0;
            battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 2,
                value >> 8, value & 0xFF, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 8) {
            /*
             * A miss for any of the three status kinds queues result 6, even on an actor
             * with a status already set.
             */
            if (primary != 0) {
                object->battle_flags |= 8;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 3,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            } else {
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 6,
                    0, 0, narrowed, g_battle_command_stream->group, 0);
            }
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 10) {
            if (primary != 0) {
                /*
                 * This arm sets mask 0x10 without the immediate stat refresh used by the
                 * single source path.
                 */
                object->battle_flags |= 16;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 7,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            } else {
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 6,
                    0, 0, narrowed, g_battle_command_stream->group, 0);
            }
            object->scheduled_time = time + local.tail.words[0];
        } else if (local.descriptor.header[1] == 4) {
            if (primary != 0) {
                object->battle_flags |= 4;
                if (secondary != 0)
                    func_0022B06C(object, &local.tail.fields.modifier);
                else
                    local.tail.fields.modifier = 0;
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 4,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            } else {
                battle_command_insert_6_payload_words(0x1F, time + local.tail.words[0], object, 6,
                    0, 0, narrowed, g_battle_command_stream->group, local.tail.fields.modifier);
            }
            object->scheduled_time = time + local.tail.words[0];
        }
        if (maximum < object->scheduled_time)
            maximum = object->scheduled_time;
    }
    /* Return to the group marker's time base before emitting the three lists. */
    --time;
    outputCount = 0;
    for (i = 0; i < selectedCount; ++i)
        local.tail.fields.selectedIds[i] = battle_roster_find_actor_index(local.selectedList.values[i]);
    local.tail.fields.selectedIds[i] = -1;
    if (local.descriptor.header[8] != 8 && local.descriptor.header[8] != 9 &&
        local.descriptor.header[8] != 10) {
        if (suppress != 0) {
            local.tail.fields.ids[outputCount] = producer;
            local.tail.fields.flags[outputCount++] = 0;
        }
    }
    for (i = 0; i < local.descriptor.count; ++i) {
        local.tail.fields.ids[outputCount] = local.descriptor.ids[i];
        local.tail.fields.flags[outputCount++] = local.descriptor.secondary[i];
    }
    local.tail.fields.flags[outputCount] = -1;
    local.tail.fields.ids[outputCount] = -1;
    battle_command_insert_4_payload_words(0x16, time + local.tail.words[0], 0, rawResult,
        (int)local.tail.fields.selectedIds, (int)local.tail.fields.ids, (int)local.tail.fields.flags);
    if (maximum < time + local.tail.words[0])
        maximum = time + local.tail.words[0];
    for (i = 0; i < selectedCount; ++i) {
        /*
         * Use the greater of pose duration and time from the marker to the last target end.
         * All contributors have zero return duration here.
         */
        local.selectedList.values[i]->field84 = local.tail.words[0];
        if (duration >= maximum - time - local.tail.words[0])
            local.selectedList.values[i]->field88 = duration;
        else
            local.selectedList.values[i]->field88 = maximum - time - local.tail.words[0];
        local.selectedList.values[i]->field8C = 0;
        local.selectedList.values[i]->scheduled_time = time + local.tail.words[0] + local.selectedList.values[i]->field88;
        if ((u32)*outTime < (u32)local.selectedList.values[i]->scheduled_time)
            *outTime = local.selectedList.values[i]->scheduled_time;
    }
    /* Add the group reserve to the latest published time and make it the new stream bound. */
    *outTime += 0x200;
    *(int *)&g_battle_command_stream->field_825[3] = *outTime;
    battle_command_insert_1_payload_word(0x20, *outTime, 0, g_battle_command_stream->group);
    return 1;
}

/* === Soldier attacks on a shared target === */
/*
 * Try a shared attack by two or three secondary class 1 actors in input. Return one for an
 * attack or a stop after the excluded turn, zero when no valid group proceeds. The first
 * member sets the timing reference for *outTime.
 */
int func_00230A9C(BattleResolutionRecord *input, int *outTime)
{
    int raw[3];
    ResolutionObject *selected[3];
    int scheduled[3];
    int values[3];
    A9CWork work;
    ResolutionObject *object;
    ResolutionObject *firstDestination;
    int firstResult;
    ResolutionObject *target;
    ResolutionObject *pendingTarget;
    ResolutionObject *excluded;
    StateBlock *source;
    StateBlock *sourceEnd;
    StateBlock *destination;
    StateBlock *failureState;
    StateBlock *failureSourceEnd;
    u32 selectedCount;
    u32 i;
    u32 j;
    int base;
    int publication;
    int objectTime;
    int deficitObjectTime;
    int publicationTime;
    int narrowed;
    int firstEvaluation;
    int duration;
    /* Separate single-definition operands preserve retail call scheduling. */
    int firstOperand;
    int innerOperand;
    int innerResult;
    int threshold;
    int decision;
    int rawMode;
    int selector;
    int startTime;
    int endTime;
    int endpoint;
    int successExtra;
    int failureExtra;
    int subtype;
    int hitCount;
    int randomWord;
    int secondEvaluation;
    int followup;
    int failureSelector;
    int auxiliary;
    int source_index;
    u32 first;
    u32 second;
    u32 third;
    u32 mixed;
    int result;
    int auxiliaryGuard;
    float rounded;
    u8 formation_column_low;
    u8 formation_row_low;

    bzero(work.words, 8);
    auxiliaryGuard = 0;
    /*
     * A slot keeps target -1 unless it can act on this pass with bits 0 through 3 clear and
     * finds a target.
     */
    for (i = 0; i < 3; ++i) {
        raw[i] = -1;
        if (battle_actor_secondary_class_is_one(input->actors[i]) == 0)
            continue;
        if (battle_actor_is_absent_or_has_flag_0(input->actors[i]) != 0)
            continue;
        if (battle_actor_has_flag_1(input->actors[i]) != 0)
            continue;
        if (battle_actor_has_flag_3(input->actors[i]) != 0)
            continue;
        if (battle_actor_has_flag_2(input->actors[i]) != 0)
            continue;
        if (((ResolutionObject *)input->actors[i])->actions_used != (int)g_battle_command_stream->word_00)
            continue;
        if (((ResolutionObject *)input->actors[i])->actions_used >= ((ResolutionObject *)input->actors[i])->action_limit)
            continue;
        firstResult = battle_select_front_row_first_target_index(input->actors[i]);
        firstDestination = ((ResolutionObject *)input->actors[i]);
        raw[i] = firstResult;
        firstDestination->target_actor_index = firstResult;
    }

    /* Prefer all three, then test pairs in slot order (0,1), (0,2), (1,2). */
    if (raw[0] != -1 && raw[0] == raw[1] && raw[0] == raw[2]) {
        for (i = 0; i < 3; ++i)
            selected[i] = ((ResolutionObject *)input->actors[i]);
        selectedCount = 3;
        pendingTarget = battle_roster_lookup_actor(raw[0]);
        target = pendingTarget;
    } else {
        if (raw[0] != -1 && raw[0] == raw[1]) {
            raw[2] = -1;
            selected[0] = (ResolutionObject *)input->actors[0];
            selected[1] = (ResolutionObject *)input->actors[1];
            pendingTarget = battle_roster_lookup_actor(raw[0]);
            excluded = (ResolutionObject *)input->actors[2];
        } else if (raw[0] != -1 && raw[0] == raw[2]) {
            raw[1] = -1;
            selected[0] = (ResolutionObject *)input->actors[0];
            selected[1] = (ResolutionObject *)input->actors[2];
            pendingTarget = battle_roster_lookup_actor(raw[0]);
            excluded = (ResolutionObject *)input->actors[1];
        } else {
            if (raw[1] == -1 || raw[1] != raw[2])
                return 0;
            raw[0] = -1;
            selected[0] = (ResolutionObject *)input->actors[1];
            selected[1] = (ResolutionObject *)input->actors[2];
            pendingTarget = battle_roster_lookup_actor(raw[1]);
            excluded = (ResolutionObject *)input->actors[0];
        }
        selectedCount = 2;
        target = pendingTarget;
        /*
         * Resolve a spare actor before checking tactic 1 or rechecking the target. A failed
         * group can therefore still change the schedule.
         */
        if (excluded != 0) {
            battle_actor_resolve_turn(excluded, outTime);
            if (battle_roster_should_stop_actions() != 0)
                return 1;
        }
    }
    if (battle_actor_get_targeting_tactic(selected[0]) == 1)
        return 0;
    if (battle_actor_is_absent_or_has_flag_0(target) != 0)
        return 0;
    formation_column_low = ((u8 *)&target->formation_column)[3];
    formation_row_low = ((u8 *)&target->formation_row)[3];
    for (i = 0; i < selectedCount; ++i)
        func_0022EF50(selected[i]);

    /*
     * Aim for the later of target time and requested time. Subtract each travel time to
     * obtain proposed starts.
     */
    if ((u32)target->scheduled_time < (u32)*outTime)
        base = *outTime;
    else
        base = target->scheduled_time;
    if (func_0020BFE4() != 0) {
        for (i = 0; i < selectedCount; ++i) {
            values[i] = battle_actor_compute_target_approach_time((BattleRosterRecord *)selected[i], (BattleRosterRecord *)target,
                                     selected[i]->world_x, selected[i]->world_z);
            scheduled[i] = base - values[i];
        }
    } else {
        for (i = 0; i < selectedCount; ++i) {
            values[i] = 0;
            scheduled[i] = base;
        }
    }
    /*
     * Shift all proposed starts by the largest positive shortfall against actor
     * availability. Each start still gets its own unsigned stream bound.
     */
    base = 0;
    for (i = 0; i < selectedCount; ++i) {
        deficitObjectTime = selected[i]->scheduled_time;
        if (scheduled[i] < deficitObjectTime && base < deficitObjectTime - scheduled[i])
            base = deficitObjectTime - scheduled[i];
    }
    g_battle_command_stream->wait++;
    if (selectedCount != 0) {
        i = 0;
        do {
            scheduled[i] += base;
            object = selected[i];
            publicationTime = object->scheduled_time;
            if (publicationTime < scheduled[i])
                publicationTime = scheduled[i];
            object->scheduled_time = publicationTime;
            if ((u32)*(int *)&g_battle_command_stream->field_825[3] < (u32)publicationTime)
                publication = publicationTime;
            else
                publication = *(int *)&g_battle_command_stream->field_825[3];
            object->scheduled_time = publication;
            battle_command_insert_actor_only(0x1C, publication, object);
            object->actions_used++;
            scheduled[i] = object->scheduled_time;
            ++i;
        } while (i < selectedCount);
    }
    /* All participants send the first actor's weapon element. */
    narrowed = equipment_get_element((u16)battle_actor_find_weapon(selected[0]));
    for (i = 0; i < selectedCount; ++i)
        battle_command_insert_1_payload_word(0x3E, scheduled[i], selected[i], (u8)narrowed);

    if (func_0020BFE4() != 0) {
        for (i = 0; i < selectedCount; ++i)
            battle_command_insert_3_payload_words(3, scheduled[i], selected[i], 0xFF,
                         selected[i]->target_actor_index, 5);
        source = (StateBlock *)(selected[0]->primary_children[0] + 0x44);
        sourceEnd = (StateBlock *)(selected[0]->primary_children[0] + 0x94);
        destination = work.fields.state.blocks;
        do {
            *destination++ = *source++;
        } while (source != sourceEnd);
        func_001F0E64(&work.fields.state.record, 6);
        /* Add the first actor's selector 6 duration to every approach. */
        base = func_001F197C(selected[0], &work.fields.state.evaluator, 0);
        for (i = 0; i < selectedCount; ++i) {
            battle_command_insert_2_payload_words(5, scheduled[i] + values[i], selected[i], 0xFF, 6);
            values[i] += base;
        }
    }

    /* One hit roll and one pose selection drive all participants. */
    firstOperand = battle_compute_accuracy_power((BattleRosterRecord *)selected[0]);
    threshold = battle_compute_evasion_power((BattleRosterRecord *)target);
    /* The cutoff is consumed before this word becomes the decision. */
    decision = battle_compute_hit_chance((BattleRosterRecord *)selected[0], (BattleRosterRecord *)target,
        firstOperand,  threshold);
    first = rand();
    second = rand();
    third = rand();
    mixed = ((first << 18) & 0x0C000000U) | (second << 15) | third;
    mixed %= 100U;
    decision = mixed < (u32)decision;
    source = (StateBlock *)(selected[0]->primary_children[0] + 0x44);
    sourceEnd = (StateBlock *)(selected[0]->primary_children[0] + 0x94);
    destination = work.fields.state.blocks;
    do {
        *destination++ = *source++;
    } while (source != sourceEnd);
    rawMode = 0;
    if (decision == 0) {
        if (battle_art_get_class_response_byte(target->primary_class_id, target->secondary_class_id) != 0)
            rawMode = 2;
        else
            rawMode = 1;
    }
    selector = (u8)battle_art_get_action_pose_selector(selected[0]->primary_class_id, selected[0]->secondary_class_id,
                                selected[0]->action_id, rawMode);
    func_001F0E64(&work.fields.state.record, selector);
    duration = func_001F197C(selected[0], &work.fields.state.evaluator, work.words);
    if (func_0020BFE4() == 0) {
        duration = 15;
        work.words[0] = 10;
    }
    for (i = 0; i < selectedCount; ++i) {
        if (func_0020BFE4() != 0) {
            if (decision != 0)
                battle_command_insert_3_payload_words(6, scheduled[i] + values[i], selected[i], 0xFF,
                             selector, selected[i]->action_id);
            else
                battle_command_insert_3_payload_words(7, scheduled[i] + values[i], selected[i], 0xFF,
                             selector, selected[i]->action_id);
        } else {
            if (decision != 0)
                battle_command_insert_3_payload_words(6, scheduled[i], selected[i], 0,
                             0, selected[i]->action_id);
            else
                battle_command_insert_3_payload_words(7, scheduled[i], selected[i], 0,
                             0, selected[i]->action_id);
        }
    }
    startTime = scheduled[0] + values[0];
    endTime = startTime + duration;
    /*
     * Effects start five units before the first actor's marker. Actual damage is scheduled
     * at the marker.
     */
    endpoint = startTime + work.words[0] - 5;
    if (decision != 0) {
        if (func_0020BFE4() != 0) {
            source_index = battle_roster_find_actor_index(selected[0]);
            battle_command_insert_4_payload_words(0x17, endpoint, 0, 0x5D, (u8)narrowed,
                         source_index, selected[0]->target_actor_index);
        }
        if (endpoint < startTime)
            startTime = endpoint;
        successExtra = func_0020BFE4() != 0 ? 25 : 5;
        if (endTime < successExtra + endpoint)
            endTime = successExtra + endpoint;
    } else if (battle_art_get_class_response_byte(target->primary_class_id, target->secondary_class_id) != 0) {
        subtype = battle_actor_is_side_one(target) != 0 ? 0x60 : 0x5F;
        if (func_0020BFE4() != 0) {
            source_index = battle_roster_find_actor_index(selected[0]);
            battle_command_insert_4_payload_words(0x17, endpoint, 0, subtype, (u8)narrowed,
                         source_index, selected[0]->target_actor_index);
        }
        if (endpoint < startTime)
            startTime = endpoint;
        failureExtra = func_0020BFE4() != 0 ? 15 : 5;
        if (endTime < endpoint + failureExtra)
            endTime = endpoint + failureExtra;
    }

    if (decision != 0) {
        hitCount = 0;
        /*
         * Each present child gets a new roll using the first actor's accuracy, even for the
         * other actors' children. Up to nine successes contribute.
         */
        for (i = 0; i < selectedCount; ++i) {
            for (j = 0; j < 3; ++j) {
                if (selected[i]->primary_children[j] != 0) {
                    innerOperand = battle_compute_accuracy_power((BattleRosterRecord *)selected[0]);
                    threshold = battle_compute_evasion_power((BattleRosterRecord *)target);
                    innerResult = battle_compute_hit_chance((BattleRosterRecord *)selected[0], (BattleRosterRecord *)target,
                                              innerOperand,  threshold);
                    randomWord = (int)func_00022e60();
                    randomWord %= 100;
                    hitCount += randomWord < innerResult;
                }
            }
        }
        /*
         * Scale only the first actor's physical power, then truncate before the amount
         * calculation.
         */
        rounded = (float)(int)((float)battle_compute_physical_attack_power((BattleRosterRecord *)selected[0],
            (BattleRosterRecord *)target) *
                              D_801F68D0[hitCount]);
        /* Retail has a zero guard separate from the one-word result.
         * The guard's original source-level purpose is unknown. */
        result = battle_compute_attack_amount((BattleRosterRecord *)selected[0], (BattleRosterRecord *)target, rounded,
            0, 0, 0);
        /* The guard stays zero here. There is no luck double or row shift on this path. */
        if (auxiliaryGuard != 0)
            auxiliary = battle_actor_can_shift_back_row((BattleRosterRecord *)target);
        else
            auxiliary = 0;
        battle_actor_schedule_damage(target, 0, scheduled[0] + values[0] + work.words[0],
                     result, 0, 0, 1, auxiliary);
        if (endTime < target->scheduled_time)
            endTime = target->scheduled_time;
    } else {
        followup = (u8)battle_art_get_class_response_byte(target->primary_class_id, target->secondary_class_id);
        source = (StateBlock *)(target->primary_children[0] + 0x44);
        sourceEnd = (StateBlock *)(target->primary_children[0] + 0x94);
        destination = work.fields.state.blocks;
        do {
            *destination++ = *source++;
        } while (source != sourceEnd);
        failureState = work.fields.state.blocks;
        battle_pose_reset_state(&work.fields.state.panel, followup == 0 ? 0x17 : 0x15);
        firstEvaluation = func_001F197C(target, &work.fields.state.evaluator, 0);
        battle_command_insert_1_payload_word(0xE, scheduled[0] + values[0] + work.words[0], target, 0xFF);
        objectTime = scheduled[0] + values[0] + work.words[0] + firstEvaluation;
        source = (StateBlock *)(target->primary_children[0] + 0x44);
        failureSourceEnd = (StateBlock *)(target->primary_children[0] + 0x94);
        do {
            *failureState++ = *source++;
        } while (source != failureSourceEnd);
        failureSelector = 0x18;
        failureState = work.fields.state.blocks; /* Keeps the state-address load in the retail branch delay slot. */
        if (followup != 0)
            failureSelector = 0x16;
        func_001F0E64(&work.fields.state.record, failureSelector);
        secondEvaluation = func_001F197C(target, &work.fields.state.evaluator, 0);
        battle_command_insert_1_payload_word(0xF, objectTime, target, 0xFF);
        /*
         * objectTime already includes the first duration. The end test adds both durations
         * again.
         */
        firstEvaluation += secondEvaluation;
        if (target->scheduled_time < objectTime + firstEvaluation)
            target->scheduled_time = objectTime + firstEvaluation;
        if (endTime < target->scheduled_time)
            endTime = target->scheduled_time;
    }
    /*
     * The active window is shared, but each actor has its own return time and nonnegative
     * remaining duration.
     */
    for (i = 0; i < selectedCount; ++i) {
        secondEvaluation = 0;
        if (func_0020BFE4() != 0) {
            secondEvaluation = battle_actor_compute_target_return_time((BattleRosterRecord *)selected[i], (BattleRosterRecord *)target,
                formation_column_low, formation_row_low,
                                             selected[i]->world_x, selected[i]->world_z);
            battle_command_insert_2_payload_words(8, scheduled[i] + values[i] + duration, selected[i], 0xFF, 11);
            battle_command_insert_2_payload_words(9, scheduled[i] + values[i] + duration + secondEvaluation,
                         selected[i], 0xFF, 12);
        }
        selected[i]->field84 = values[i];
        selected[i]->field88 = endTime - startTime;
        selected[i]->field8C = duration + secondEvaluation - selected[i]->field88;
        if (selected[i]->field8C < 0)
            selected[i]->field8C = 0;
        selected[i]->scheduled_time = scheduled[i] + values[i] + duration + secondEvaluation;
    }
    *outTime = scheduled[0] + selected[0]->field84 + selected[0]->field88;
    return 1;
}

/* === Legion support === */
/*
 * Schedule support from side_selector against all present undefeated opponents. Return zero
 * for a side already marked, no soldiers or no targets. On success mark the side, advance
 * *outTime through the attack and return one.
 */
static int battle_schedule_legion_support_attack(int *outTime, int side_selector)
{
    BattleRosterRecord temporary_actor;
    BattleRosterRecord *allocated[4];
    /* Six is a storage hypothesis, not a proved selected-count bound.
       Preserve the original uncapped scan and all consumers. */
    BattleRosterRecord *selected[6];
    int free_actor_indices[4];
    int prior[6];
    int calculated[6];
    int duration[6];
    int difference;
    BattleRosterRecord *actor;
    BattleRosterRecord *candidate_actor;
    BattleRosterRecord *free_actor;
    BattleRosterRecord *scheduled_actor;
    BattleCommandStream *context;
    u8 *scene_bytes;
    int quantity;
    /* The growing count dies at its snapshot; this word then holds the scale. */
    int countOrAmount;
    int count;
    int requested;
    int i;
    int accepted;
    int bit;
    int value;
    int clamped;
    int maximum;
    int offset;
    int chunk;
    int remaining;
    /* Free-record count dies before this word becomes the object duration. */
    int objectDuration;
    int capturedDuration;
    int stepTime;
    int stepValue;
    /* Signed prior difference dies before the reloaded field is compared unsigned. */
    int previousDifference;
    u32 currentTime;

    difference = 0;
    /* difference is still zero: this tests every nonzero 32-bit selector.
       KMC retains this comparison allocation after folding the test,
       preserving the retail frame without another emitted instruction. */
    /* The resolution byte tracks side zero with mask 1 and the other side with mask 2. */
    if ((u32)side_selector > (u32)difference)
        bit = g_battle_command_stream->resolution_byte & 2;
    else
        bit = g_battle_command_stream->resolution_byte & 1;
    if (bit != 0)
        return 0;
    quantity = battle_count_legion_support_soldiers(side_selector);
    countOrAmount = 0;
    if ((u32)countOrAmount >= (u32)quantity)
        return 0;
    for (i = 0; i < 20; ++i) {
        candidate_actor = battle_roster_lookup_actor(i);
        if (battle_actor_is_absent_or_has_flag_0(candidate_actor) != 0)
            continue;
        if (side_selector != 0)
            accepted = battle_actor_is_side_zero(candidate_actor);
        else
            accepted = battle_actor_is_side_one(candidate_actor);
        if (accepted != 0) {
            selected[countOrAmount] = candidate_actor;
            ++countOrAmount;
        }
    }
    count = countOrAmount;
    if (count == 0)
        return 0;

    /*
     * Request one slot for 1 to 3 soldiers, two for 4 to 6, three for 7 to 9 and four from
     * 10 upward.
     */
    requested = 1;
    if ((u32)(quantity - 1) >= 3) {
        if ((u32)(quantity - 4) < 3)
            requested = 2;
        else {
            requested = 4;
            if ((u32)(quantity - 7) < 3)
                requested = 3;
        }
    }
    bzero(&calculated[0], 20);
    bzero(&duration[0], 20);
    bzero(&prior[0], 20);
    bzero(&temporary_actor, 0xF8);
    if (side_selector != 0) {
        battle_roster_init_actor_from_scenario_member(&temporary_actor, 0);
        context = g_battle_command_stream;
        bit = context->resolution_byte | 2;
        context->resolution_byte = bit;
    } else {
        battle_roster_init_actor_from_army_member(&temporary_actor, 0);
        context = g_battle_command_stream;
        bit = context->resolution_byte | 1;
        context->resolution_byte = bit;
    }
    /* Use member zero with kind 0 and the front attack for class pair (1, 1). */
    temporary_actor.action_kind = 0;
    temporary_actor.action_id = class_get_front_row_attack_id(1, 1) & 0xFF;
    /*
     * Divide (targets + 5) by twice the target count as integers first. Multiply that
     * factor by the soldier count, divide by 12.0 and truncate again.
     */
    countOrAmount = (int)(((float)((count + 5) / (count * 2)) *
                        (float)quantity) / 12.0f);
    maximum = *outTime;
    for (i = 0; i < count; ++i) {
        if (maximum < selected[i]->scheduled_time)
            maximum = selected[i]->scheduled_time;
        /*
         * With two targets and eleven soldiers the scale is zero, so both clamped amounts
         * are one. No separate accuracy or critical roll occurs here.
         */
        value = countOrAmount * battle_resolve_single_attack_amount(&temporary_actor, selected[i], 0, 0, 0);
        calculated[i] = value;
        if (value <= 0)
            value = 1;
        clamped = value;
        if (clamped >= 10000)
            clamped = 9999;
        calculated[i] = clamped;
    }

    g_battle_command_stream->wait++;
    objectDuration = 0;
    i = 0;
    /*
     * Search the scene roster at +0x1C4 in 0xF8 byte steps. The later loop assumes enough
     * slots with primary class zero.
     */
    offset = 0x1C4;
    scene_bytes = (u8 *)g_battle_scene_context;
    for (; i < 20; ++i, offset += 0xF8) {
        free_actor = (BattleRosterRecord *)(scene_bytes + offset);
        if (free_actor->primary_class_id.word == 0) {
            allocated[objectDuration] = free_actor;
            free_actor_indices[objectDuration] = i;
            ++objectDuration;
            if (objectDuration == requested)
                break;
        }
    }
    /*
     * Only the target pointers are sorted. The previously calculated amounts remain in scan
     * order and are consumed by index below.
     */
    func_002101DC(&selected[0], count, 4, func_002331AC);
    for (i = 0; i < requested; ++i) {
        /*
         * Command 0x3B takes up to three soldiers per slot. All slots receive 0x3C together
         * 45 units later.
         */
        remaining = quantity - 3;
        chunk = 3;
        if (remaining < 0)
            chunk = quantity;
        battle_command_insert_4_payload_words(0x3B, maximum, allocated[i], 0xFF,
                     chunk, side_selector, i);
        battle_command_insert_1_payload_word(0x3C, maximum + 45, allocated[i], 0xFF);
        quantity = remaining;
    }
    maximum += 45;
    /*
     * The temporary actor starts ten rows from row 4 in either direction. Both travel
     * calculations divide distance by 15.
     */
    if (side_selector != 0)
        temporary_actor.formation_row = 14;
    else
        temporary_actor.formation_row = -6;
    /* Keep the capture, index reset and unconditional copy separate.
       The explicit positive-count entry avoids KMC folding the index test
       and moving its reset past the return-value capture. */
    capturedDuration = battle_actor_scaled_distance_from_center_row(&temporary_actor, 15);
    i = 0;
    objectDuration = capturedDuration;
    if (count > 0) {
        do {
            actor = selected[i];
            duration[i] = battle_actor_scaled_distance_from_center_row(actor, 15);
            stepValue = calculated[i];
            prior[i] = actor->scheduled_time;
            /* Apply damage at entry time plus 45 plus this target's travel duration. */
            stepTime = maximum + duration[i];
            battle_actor_schedule_damage(actor, 0, stepTime, stepValue, 0, 0, 1, 0);
            ++i;
        } while (i < count);
    }
    for (i = 0; i < requested; ++i) {
        scheduled_actor = allocated[i];
        difference = objectDuration - duration[0];
        battle_command_insert_1_payload_word(0x3D, maximum + objectDuration, scheduled_actor, 0xFF);
    }
    /*
     * Start at the temporary actor's end. Raise each actor to at least its prior time plus
     * the gap between the temporary and first target durations. Then take the unsigned
     * maximum with the running end and store it in both. Earlier actors are never
     * revisited.
     */
    *outTime = maximum + duration[0] + difference;
    for (i = 0; i < count; ++i) {
        actor = selected[i];
        previousDifference = actor->scheduled_time - prior[i];
        if (previousDifference < difference)
            actor->scheduled_time += difference - previousDifference;
        previousDifference = actor->scheduled_time;
        currentTime = *outTime;
        if (currentTime < (u32)previousDifference)
            *outTime = previousDifference;
        else
            actor->scheduled_time = currentTime;
    }
    return 1;
}

/* === Row initiative === */
/*
 * Return one if actor contributes agility this pass. Occupying a row requires bit 0 clear,
 * but scoring additionally excludes bit 1.
 */
static inline int object_qualified(BattleRosterRecord *actor)
{
    if (actor == 0)
        return 0;
    if ((actor->battle_flags & 3) != 0)
        return 0;
    if (actor->actions_used >= actor->action_limit)
        return 0;
    return actor->actions_used == (int)g_battle_command_stream->word_00;
}

/* Group eligible actors by formation row and prioritize groups by agility. */
/*
 * Fill six records for rows 0, 1, 2, 6, 7 and 8. Select one front row per side by position
 * and move the higher scoring one to records[0]. Adjacent swaps preserve the relative order
 * of the other rows.
 */
void battle_build_row_action_order(BattleResolutionRecord *records)
{
    BattleRosterRecord *actor;
    BattleRosterRecord *displaced_actor;
    BattleResolutionRecord swap_record;
    int i;
    int record_index;
    int lower_side_record;
    int upper_side_record;

    bzero(records, 6 * sizeof(*records));
    records[0].formation_row = 0;
    records[1].formation_row = 1;
    records[2].formation_row = 2;
    records[3].formation_row = 6;
    records[4].formation_row = 7;
    records[5].formation_row = 8;

    for (i = 0; i < 20; ++i) {
        actor = battle_roster_lookup_actor(i);
        if (actor == 0 || battle_actor_is_absent_or_has_flag_0(actor) ||
            actor->actions_used != (int)g_battle_command_stream->word_00 ||
            actor->actions_used >= actor->action_limit)
            continue;

        /* The raw slot domain is an upstream precondition of the original path. */
        record_index = actor->formation_row;
        if (record_index >= 6)
            record_index -= 3;

        if (records[record_index].actors[0] == 0) {
            records[record_index].actors[0] = actor;
            continue;
        }
        /*
         * Only strictly greater agility displaces an actor from the first two slots. The
         * remaining actor takes the third.
         */
        displaced_actor = records[record_index].actors[0];
        if (displaced_actor->agility < actor->agility) {
            records[record_index].actors[0] = actor;
            actor = displaced_actor;
        }

        if (records[record_index].actors[1] == 0) {
            records[record_index].actors[1] = actor;
            continue;
        }
        displaced_actor = records[record_index].actors[1];
        if (displaced_actor->agility < actor->agility) {
            records[record_index].actors[1] = actor;
            actor = displaced_actor;
        }
        records[record_index].actors[2] = actor;
    }

    /*
     * Sum the agility of up to two qualifying actors. With all three, use third + (first +
     * second) / 2, dropping the fraction. For example, 90, 70 and 40 score 120.
     */
    for (i = 0; i < 6; ++i) {
        int score;
        if (object_qualified(records[i].actors[0])) {
            if (object_qualified(records[i].actors[1])) {
                if (object_qualified(records[i].actors[2])) {
                    score = records[i].actors[2]->agility +
                        ((records[i].actors[1]->agility + records[i].actors[0]->agility) >> 1);
                } else {
                    score = records[i].actors[1]->agility + records[i].actors[0]->agility;
                }
            } else if (object_qualified(records[i].actors[2])) {
                score = records[i].actors[2]->agility + records[i].actors[0]->agility;
            } else {
                score = records[i].actors[0]->agility;
            }
        } else if (object_qualified(records[i].actors[1])) {
            if (object_qualified(records[i].actors[2])) {
                score = records[i].actors[2]->agility + records[i].actors[1]->agility;
            } else {
                score = records[i].actors[1]->agility;
            }
        } else if (object_qualified(records[i].actors[2])) {
            score = records[i].actors[2]->agility;
        } else {
            score = 0;
        }
        records[i].agility_score = score;
    }

    /*
     * Only the largest occupied row below 6 and the smallest occupied row at or above 6
     * compete, even if another row scores higher.
     */
    lower_side_record = -1;
    upper_side_record = -1;
    for (i = 0; i < 6; ++i) {
        if (records[i].actors[0] != 0) {
            if (records[i].formation_row >= 6) {
                if (upper_side_record < 0 || records[i].formation_row < records[upper_side_record].formation_row)
                    upper_side_record = i;
            } else {
                if (lower_side_record < 0 || records[lower_side_record].formation_row < records[i].formation_row)
                    lower_side_record = i;
            }
        }
    }

    if (upper_side_record >= 0 && lower_side_record < 0) {
        i = upper_side_record;
    } else if (lower_side_record >= 0 && upper_side_record < 0) {
        i = lower_side_record;
    } else if (upper_side_record >= 0 && lower_side_record >= 0) {
        /* KMC reverses the two ADD operands for ordinary indexed pointers here.
         * Form the real 36-byte offsets first to retain the original order;
         * both category indices have already been bounded to 0..5. */
        BattleResolutionRecord *aboveRecord = (BattleResolutionRecord *)
            ((u32)(upper_side_record * 0x24) + (u32)records);
        BattleResolutionRecord *belowRecord = (BattleResolutionRecord *)
            ((u32)(lower_side_record * 0x24) + (u32)records);
        int aboveScore = aboveRecord->agility_score;
        int belowScore = belowRecord->agility_score;
        i = lower_side_record;
        /* Equal scores favor the row in the 6 to 8 range. */
        if (aboveScore >= belowScore)
            i = upper_side_record;
    } else {
        i = 0;
    }

    while (i != 0) {
        swap_record = records[i];
        records[i] = records[i - 1];
        records[i - 1] = swap_record;
        --i;
    }
}

/* Move the selected actor's row to the front, rebuilding the list if needed. */
/*
 * With clash bit 0x40 and the request at +0x6074, prioritize the first present undefeated
 * side one actor in roster order. Only finding that actor in records clears the request.
 */
void battle_prioritize_side_one_row(BattleResolutionRecord *records)
{
    BattleRosterRecord *actor;
    BattleResolutionRecord temporary;
    int i;
    u32 j;

    if (!battle_get_clash_flag_40())
        return;
    if (!g_battle_scene_context->field_6074)
        return;

    for (i = 0; i < 20; ++i) {
        actor = battle_roster_lookup_actor(i);
        if (!battle_actor_is_absent_or_has_flag_0(actor) && !battle_actor_is_side_zero(actor))
            break;
    }
    if (i >= 20)
        return;

    for (i = 0; i < 6; ++i) {
        for (j = 0; j < 3; ++j) {
            if (records[i].actors[j] == actor) {
                while (i != 0) {
                    temporary = records[i];
                    records[i] = records[i - 1];
                    records[i - 1] = temporary;
                    --i;
                }
                g_battle_scene_context->field_6074 = 0;
                return;
            }
        }
    }

    /*
     * A missing row costs one recorded use before the recursive retry. There is no lower
     * bound check here.
     */
    --actor->actions_used;
    battle_build_row_action_order(records);
    battle_prioritize_side_one_row(records);
}

/* === Opening action === */
/*
 * Use input[2] as the attack and input[1] as the effect. Resolve pattern 10 with a
 * temporary actor and clear its slot on exit. Empty expansion returns zero. Otherwise queue
 * the group, add 0x200 to *outTime and return one.
 */
static int func_00232458(u8 *input, int *outTime)
{
    DispatchDescriptor descriptor;
    DispatchLists lists;
    BattleRosterRecord *temporary_actor;
    BattleRosterRecord *actor;
    BattleRosterRecord *scanObject;
    u8 *global;
    int i;
    int j;
    int copyWord;
    int offset;
    int idOffset;
    int identifierOrNumerator;
    int initialInput2;
    int side;
    int producer;
    int narrowed;
    int time;
    int maximum;
    int threshold;
    int value;
    u8 *valueAddress;
    int primary;
    int secondary;
    int mode;
    int repeated;
    int producerInputOrRepeatLimit;
    int repeatPredicate;
    int special;
    /* The early identifier and later signed quarter numerator have disjoint uses.
       Keeping their real phases in one word preserves the call-crossing constraint. */
    u32 third;
    u32 mainMix;
    u32 mainFirst;
    u32 mainSecond;

    bzero(&descriptor, 0x80);
    descriptor.header[0] = g_battle_action_table[input[2]].bytes[2];
    descriptor.header[1] = g_battle_action_table[input[2]].bytes[3];
    descriptor.header[2] = g_battle_action_table[input[2]].bytes[4];
    descriptor.header[3] = g_battle_action_table[input[2]].bytes[5];
    descriptor.header[4] = g_battle_action_table[input[2]].bytes[6];
    descriptor.header[5] = g_battle_action_table[input[2]].bytes[7];
    descriptor.header[6] = g_battle_action_table[input[2]].bytes[8];
    descriptor.header[7] = g_battle_action_table[input[2]].bytes[9];
    descriptor.header[8] = 10;
    i = 0;
    global = (u8 *)g_battle_scene_context;
    offset = 0x1C4;
    /*
     * Both class words must be zero. There is no failure branch if every roster slot is
     * occupied.
     */
    for (; i < 20; ++i, offset += 0xF8) {
        temporary_actor = (BattleRosterRecord *)(global + offset);
        if (temporary_actor->primary_class_id.word == 0 && temporary_actor->secondary_class_id.word == 0)
            break;
    }
    /* Set up army member 1 at column 1, row 7 as a kind 3 source. */
    battle_roster_init_actor_from_army_member(temporary_actor, 1);
    temporary_actor->formation_row = 7;
    temporary_actor->formation_column = 1;
    initialInput2 = input[2];
    temporary_actor->action_kind = 3;
    temporary_actor->action_id = initialInput2;
    identifierOrNumerator = battle_select_rear_row_first_target_index(temporary_actor);
    side = battle_actor_is_side_zero(temporary_actor);
    /* The real fourth producer argument and later scan limit have disjoint uses. */
    producerInputOrRepeatLimit = input[1];
    producer = battle_choose_best_pattern_target(identifierOrNumerator, descriptor.header[8], side,
        producerInputOrRepeatLimit);
    /* Hard mode10 selects six producer iterations; later deletion only shrinks it. */
    battle_expand_target_pattern(&descriptor, descriptor.header[8], producer);
    if (descriptor.count == 0) {
        bzero(temporary_actor, 0xF8);
        return 0;
    }
    /*
     * The same temporary actor supplies all three power inputs. Command 0x40 starts at zero
     * and results use time one.
     */
    battle_evaluate_combined_attack_amounts(&descriptor, temporary_actor, temporary_actor, temporary_actor);
    narrowed = (s16)func_0025FD00((u16)input[1]);
    time = 1;
    g_battle_command_stream->wait++;
    battle_command_insert_without_actor(0x40, 0);
    g_battle_command_stream->group++;
    maximum = 0;
    for (i = 0; i < descriptor.count; ++i) {
        special = 0;
        idOffset = i * 4;
        /* Actual ID address precedes the random/result phase of this MIPS word. */
        secondary = idOffset + (int)&descriptor;
        actor = battle_roster_lookup_actor(((int *)secondary)[4]);
        if (actor == 0)
            continue;
        /*
         * Repeated targets can already be defeated by earlier hits. Compact the descriptor
         * and retry this index.
         */
        if (battle_actor_is_absent_or_has_flag_0(actor) != 0) {
            j = i;
            if (j < descriptor.count - 1) {
                do {
                    descriptor.ids[j] = descriptor.ids[j + 1];
                    descriptor.halfwords[j] = descriptor.halfwords[j + 1];
                    descriptor.bytes[j] = descriptor.bytes[j + 1];
                    descriptor.values[j] = descriptor.values[j + 1];
                    ++j;
                } while (j < descriptor.count - 1);
            }
            --i;
            --descriptor.count;
            continue;
        }
        threshold = battle_compute_evasion_power((BattleRosterRecord *)actor);
        valueAddress = (u8 *)(i * 2 + (int)&descriptor);
        threshold = battle_compute_hit_chance((BattleRosterRecord *)temporary_actor, (BattleRosterRecord *)actor,
            ((u16 *)valueAddress)[28],  threshold);
        mainFirst = rand();
        mainSecond = rand();
        third = rand();
        mainMix = ((mainFirst << 18) & 0x0C000000U) | (mainSecond << 15) | third;
        value = ((s16 *)valueAddress)[48];
        /*
         * The opening primary uses the roll directly. Only the extra effect goes through
         * the protection test here.
         */
        primary = (u32)threshold > mainMix % 100U;
        descriptor.primary[i] = primary;
        secondary = 0;
        lists.modifier = 0;
        if (descriptor.header[4] == 8) {
            lists.modifier = descriptor.header[5];
            /*
             * Selector 2 always passes to protection. Selectors 4, 5, 6 and 11 need a hit
             * plus a half chance roll, no further test, lethal damage or a quarter chance
             * roll respectively.
             */
            switch (descriptor.header[7]) {
            case 4:
                if (primary != 0) {
                    u32 halfFirst;
                    u32 halfSecond;
                    u32 halfMix;
                    halfFirst = rand();
                    halfSecond = rand();
                    third = rand();
                    halfMix = ((halfFirst << 18) & 0x0C000000U) | (halfSecond << 15) | third;
                    secondary = threshold / 2;
                    secondary = (u32)secondary > halfMix % 100U;
                }
                break;
            case 5:
                secondary = primary;
                break;
            case 6:
                if (primary != 0 && value >= actor->hp)
                    secondary = 1;
                break;
            case 2:
                secondary = 1;
                break;
            case 11:
                if (primary != 0) {
                    u32 quarterSecond;
                    u32 quarterMix;
                    u32 quarterThird;
                    secondary = rand();
                    quarterSecond = rand();
                    quarterThird = rand();
                    identifierOrNumerator = threshold;
                    if (identifierOrNumerator < 0)
                        identifierOrNumerator += 3;
                    quarterMix = (((u32)secondary << 18) & 0x0C000000U) | (quarterSecond << 15) | quarterThird;
                    secondary = identifierOrNumerator >> 2;
                    secondary = (u32)secondary > quarterMix % 100U;
                }
                break;
            default:
                break;
            }
            if (secondary != 0)
                secondary = battle_effect_passes_protection_check(lists.modifier, actor);
        }
        descriptor.secondary[i] = secondary;
        if (primary != 0) {
            func_0022A7B8(actor, 0, time, value, narrowed, 0);
            mode = -1;
            if (g_battle_action_table[input[2]].bytes[1] == 10)
                mode = 1;
            else if (g_battle_action_table[input[2]].bytes[1] == 2)
                mode = 2;
            if (mode != -1) {
                producerInputOrRepeatLimit = descriptor.count;
                {
                    DispatchDescriptor *repeatDescriptor = &descriptor;
                    int repeatCursor;
                    int repeatCount;
                    repeatCursor = i;
                    repeatCount = 0;
                    for (; repeatCursor < producerInputOrRepeatLimit; ++repeatCursor)
                        repeatCount += repeatDescriptor->ids[i] == repeatDescriptor->ids[repeatCursor];
                    repeated = repeatCount;
                }
                /*
                 * Pattern 10 can draw the same actor repeatedly. Check a class change only
                 * on its final occurrence.
                 */
                repeatPredicate = repeated ^ 1;
                if (repeatPredicate == 0)
                    special = battle_find_triggered_class_change((BattleRosterRecord *)actor,  mode);
            }
            if (special != 0 && battle_actor_is_absent_or_has_flag_0(actor) == 0 && battle_actor_has_flag_1(actor) == 0) {
                battle_command_insert_6_payload_words(0x1F, time, actor, 13, value >> 8, value & 0xFF,
                             narrowed, g_battle_command_stream->group, (u8)special);
                battle_roster_change_actor_secondary_class(actor, special);
            } else {
                /*
                 * Only success applies the extra locally. A failed test can still leave
                 * header[5] in the kind 0 payload.
                 */
                if (secondary != 0)
                    func_0022B06C(actor, &lists.modifier);
                battle_command_insert_6_payload_words(0x1F, time, actor, 0, value >> 8, value & 0xFF,
                             narrowed, g_battle_command_stream->group, lists.modifier);
                actor->scheduled_time = time;
            }
        } else {
            /* Apply the same half amount and [1, 9999] clamp as other damage packets. */
            value /= 2;
            if (value <= 0)
                value = 1;
            if (value >= 10000)
                value = 9999;
            battle_command_insert_6_payload_words(0x1F, time, actor, 1, value >> 8, value & 0xFF,
                         narrowed, g_battle_command_stream->group, 0);
            func_0022A7B8(actor, 0, time, value, narrowed, 0);
            actor->scheduled_time = time;
        }
        if (maximum < actor->scheduled_time)
            maximum = actor->scheduled_time;
    }
    /*
     * Find a side zero source for playback, excluding the temporary slot and actors with
     * bit 12 set.
     */
    for (i = 0; i < 20; ++i) {
        scanObject = battle_roster_lookup_actor(i);
        if (battle_actor_is_absent_or_has_flag_0(scanObject) != 0)
            continue;
        if (battle_actor_has_flag_12(scanObject) != 0)
            continue;
        if (battle_actor_is_side_one(scanObject) == 0 && (void *)temporary_actor != scanObject)
            break;
    }
    lists.single[0] = battle_roster_find_actor_index(scanObject);
    lists.single[1] = -1;
    --time;
    /* The 0x16 list has zero flags for all targets regardless of their secondary results. */
    for (i = 0; i < descriptor.count; ++i) {
        lists.ids[i] = descriptor.ids[i];
        lists.flags[i] = 0;
    }
    lists.flags[i] = -1;
    lists.ids[i] = -1;
    battle_command_insert_4_payload_words(0x16, time, 0, input[1],
        (int)lists.single, (int)lists.ids, (int)lists.flags);
    battle_command_insert_1_payload_word(0x3E, time, scanObject, 8);
    /* This final maximum update is otherwise dead. KMC late jump cleanup
       leaves its spill reload in the retail code; it does not set outTime. */
    if (maximum < time)
        maximum = time;
    *outTime += 0x200;
    *(int *)&g_battle_command_stream->field_825[3] = *outTime;
    battle_command_insert_1_payload_word(0x20, *outTime, 0, g_battle_command_stream->group);
    bzero(temporary_actor, 0xF8);
    return 1;
}

/*
 * An inline parameter keeps these two output addresses as direct call arguments.
 * A separate early address invariant changes LOOP hoisting and the saved frame.
 */
/* Attempt support for side and retain any update to *outTime, ignoring the success code. */
static inline void resolve_side(int *outTime, int side)
{
    battle_schedule_legion_support_attack(outTime, side);
}

/* === Command stream construction === */
/*
 * Simulate turns on the scene roster, write timed commands and reset the playback cursor
 * and clocks. Callers that need the starting actors again can restore a snapshot, as the
 * persuasion sequence does.
 */
void battle_build_command_stream(void)
{
    struct {
        BattleResolutionRecord records[6];
        int outTime;
    } work;
    BattleResolutionRecord selected;
    BattleRosterRecord *actor;
    BattleCommandStream *initialContext;
    BattleCommandStream *finalContext;
    BattleCommandStream *clearContext;
    BattleSceneContext *global;
    u8 *descriptor;
    int i;
    int maximum;
    int stopped;
    int oldRetry;
    int empty;
    int retries;
    u16 descriptorIndex;
    u32 globalTime;
    u32 finalTime;
    /* Sharing the count/time scalar preserves its saved register across these phases. */
    int savedValue;

    battle_load_lookup_tables();
    /*
     * Reset group state, pass and time bound. The per side support mask in resolution_byte
     * survives this initialization.
     */
    g_battle_command_stream->group = 0;
    g_battle_command_stream->field_822 = 0;
    initialContext = g_battle_command_stream;
    initialContext->wait = 0;
    initialContext->wait_limit = 0;
    global = g_battle_scene_context;
    initialContext->length = 0;
    *(u32 *)&initialContext->field_825[3] = 0;
    initialContext->word_00 = 0;
    global->field_6088 = 0;
    clearContext = g_battle_command_stream;
    global->result_flags = 0;
    bzero(clearContext->commands, sizeof(clearContext->commands));
    for (i = 0; i < 20; ++i) {
        actor = battle_roster_lookup_actor(i);
        if (actor != 0)
            actor->scheduled_time = 0;
    }

    /*
     * A nonzero halfword requests an opening action. Index with its low byte and consume
     * the option bit and request even if expansion fails.
     */
    descriptorIndex = *(u16 *)g_battle_scene_context->field_6076;
    work.outTime = 0;
    if (descriptorIndex != 0) {
        descriptor = (u8 *)battle_get_enabled_attack_option(descriptorIndex & 0xFF);
        /* The original has no local bit-index guard; its byte domain is upstream. */
        D_801939CC &= ~(1u << descriptor[0]);
        func_00232458(descriptor, &work.outTime);
        *(u16 *)g_battle_scene_context->field_6076 = 0;
    }

    for (;;) {
        /*
         * Stop on a forced result, an empty eligible side or no eligible actor with actions
         * left. The roster checks exclude actor bits 0, 1 and 12.
         */
        if (g_battle_scene_context->forced_result_mode != 0 || battle_roster_should_stop_actions() != 0)
            break;
        battle_build_row_action_order(work.records);
        battle_prioritize_side_one_row(work.records);
        stopped = 0;
        retries = 3;
        do {
            if (work.records[0].actors[0] == 0) {
                int firstQuantity;
                int secondQuantity;
                int side;
                int complete;

                /*
                 * An empty head advances the pass. Only a clear session word and clear clash
                 * mask 0x08 permit support between passes.
                 */
                g_battle_command_stream->word_00++;
                if (battle_get_session_flags() == 0 && battle_get_clash_flag_08() == 0) {
                    firstQuantity = battle_count_legion_support_soldiers(0);
                    secondQuantity = battle_count_legion_support_soldiers(1);
                    savedValue = (firstQuantity != 0) + (secondQuantity != 0);
                } else {
                    savedValue = 0;
                }
                if (savedValue != 0) {
                    /*
                     * The helper compares first member intelligence when both sources exist.
                     * Try the opposite side only when both quantities were nonzero and combat
                     * continues.
                     */
                    side = battle_choose_legion_support_first_side();
                    resolve_side(&work.outTime, side);
                    if (battle_roster_should_stop_actions() != 0) {
                        complete = 1;
                    } else {
                        switch (savedValue) {
                        case 2:
                            resolve_side(&work.outTime, side == 0);
                            if (battle_roster_should_stop_actions() != 0) {
                                complete = 1;
                                break;
                            }
                        default:
                            complete = 0;
                            break;
                        }
                    }
                } else {
                    complete = 0;
                }
                if (complete) {
                    stopped = 1;
                    break;
                }

                /*
                 * Rebuild after each empty pass. The side one override runs only outside this
                 * retry loop.
                 */
                battle_build_row_action_order(work.records);
                /* Test before decrement: the missing-head path may run four times. */
                oldRetry = retries;
                --retries;
            } else {
                break;
            }
        } while (oldRetry);
        empty = work.records[0].actors[0] == 0;
        if (empty | stopped) {
            break;
        }
        /*
         * Try the shared soldier target first, then a combined action. Either success skips
         * the individual turns for this row.
         */
        selected = work.records[0];
        if (func_00230A9C(&selected, &work.outTime) != 0 ||
            battle_try_resolve_combined_row_attack(&selected, &work.outTime) != 0) {
            if (battle_roster_should_stop_actions() != 0)
                break;
            continue;
        }
        if (selected.actors[0] == 0)
            continue;
        battle_actor_resolve_turn(selected.actors[0], &work.outTime);
        if (battle_roster_should_stop_actions() != 0)
            break;
        if (selected.actors[1] == 0)
            continue;
        battle_actor_resolve_turn(selected.actors[1], &work.outTime);
        if (battle_roster_should_stop_actions() != 0)
            break;
        if (selected.actors[2] == 0)
            continue;
        battle_actor_resolve_turn(selected.actors[2], &work.outTime);
        if (battle_roster_should_stop_actions() != 0)
            break;
    }

    /*
     * Use the latest actor time or group bound for the final command. The running row time
     * is not consulted here.
     */
    maximum = 0;
    for (i = 0; i < 20; ++i) {
        actor = battle_roster_lookup_actor(i);
        if (actor != 0 && maximum < actor->scheduled_time)
            maximum = actor->scheduled_time;
        finalTime = maximum;
    }
    globalTime = *(u32 *)&g_battle_command_stream->field_825[3];
    if (globalTime >= finalTime)
        finalTime = globalTime;
    savedValue = finalTime;
    g_battle_scene_context->field_6086 = 0;
    /*
     * Set +0x6086 only in these clash or session modes when a side is empty or a result is
     * forced.
     */
    if ((battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0) &&
        (battle_roster_either_side_has_no_eligible_actors() != 0 || g_battle_scene_context->forced_result_mode != 0))
        g_battle_scene_context->field_6086 = 1;
    /* Leave 20 units after the last scheduled bound before stopping playback. */
    battle_command_insert_without_actor(0x41, (u32)savedValue + 20);
    battle_free_lookup_tables();
    finalContext = g_battle_command_stream;
    finalContext->group = 0;
    finalContext->cursor = 0;
    finalContext->elapsed = 0;
    finalContext->time = 0;
    g_battle_command_stream->field_822 = 0;
    g_battle_command_stream->word_00 = 0;
}

/*
 * Compare two support target pointer slots by row. Return a signed difference for ascending
 * rows on side zero or descending rows on side one.
 */
int func_002331AC(const void *left_slot, const void *right_slot)
{
    BattleRosterRecord *left = *(BattleRosterRecord *const *)left_slot;
    BattleRosterRecord *right = *(BattleRosterRecord *const *)right_slot;

    if (battle_actor_is_side_zero(left)) {
        return left->formation_row - right->formation_row;
    }
    return right->formation_row - left->formation_row;
}
