#include "game/battle_scene.h"
#include "game/combat_selector.h"
#include "game/combat_state.h"

typedef struct {
    s16 origin_x;
    s16 origin_y;
    u8 unk_04[4];
    s16 lower_x;
    s16 lower_y;
    u16 upper_x;
    u16 upper_y;
    u16 flags;
    u8 unk_12[2];
    Func001F1218State state;
} PrimaryRecord;

typedef union {
    Func001F1218State update;
    Func001F0E64Record selector;
} SecondaryState;

typedef struct {
    u8 unk_00[0x1E];
    s16 position;
    u8 unk_20[0x24];
    SecondaryState state;
} SecondaryCore;

typedef struct {
    SecondaryCore core;
    u32 flags;
} SecondaryRecord;

typedef struct {
    SecondaryRecord *record;
    u8 unk_04[0x28];
    u16 reset_base;
    u8 unk_2E[0xA];
    u16 frame_limit;
    u16 frame_step;
    u8 unk_3C[0xC];
    s32 extent;
} SecondaryEntry;

extern s8 D_801CEAA9;
extern u8 *D_801D07D0;
extern u32 D_801D07D4;
extern u32 D_801D07D8;
extern u32 D_801D07E0;
extern u16 D_801D07F4;
extern u16 D_801D07F6;
extern u16 D_801D07F8;
extern u16 D_801D07FA;
extern u16 D_801D07FC;
extern u16 D_801D07FE;
extern u16 D_801D0800;
extern u16 D_801D0802;
extern s16 D_801D0804;
extern s16 D_801D0806;
extern s16 D_801D0808;
extern s16 D_801D080A;
extern s8 D_801D080C;
extern s8 D_801D080D;

void func_001FF8E0(void);
void func_002013D0(void);

void func_001FFE80(void)
{
    /* The primary correction and secondary position use disjoint live ranges.
     * Sharing their real short keeps the required KMC allocation order. */
    s16 original_short;
    s16 field0c_val;
    s16 upper_x_val;
    s16 field0c_upper;
    s16 lower_y_val;
    s16 field0e_val;
    s16 upper_y_val;
    s16 field0e_upper;
    s16 saved_field0e;
    s32 core_position;
    s16 core_field0e;
    s16 current_frame;
    s32 total_position;
    s32 primary_offset;
    s32 secondary_offset;
    u16 prev_frame;
    u16 saved_field0c;
    u16 saved_field10;
    u16 reset_base;
    u32 index;
    u8 timer_a;
    u8 timer_b;
    SecondaryRecord *pre_record;
    SecondaryCore *core;
    u32 entry_addr;
    SecondaryEntry *entry_ptr;
    PrimaryRecord *primary_rec;
    SecondaryRecord *post_record;
    SecondaryEntry *sec_entry;
    BattleCommandStream *cmd_stream;
    /* Retain the existing unaccessed automatic reserve from the production
     * source. Removing it changes KMC frame 152 to 128; its original type and
     * purpose are unknown. No new reserve is introduced by this retry. */
    s32 frame_padding[6];

    index = 0;
    if (D_801D07D4 != 0) {
        primary_offset = 0;
        do {
            primary_rec = (PrimaryRecord *)(D_801D07D0 + primary_offset);
            func_001F1218(&primary_rec->state, 0x100, 0, 0, 0);
            if (primary_rec->flags & 1) {
                original_short = primary_rec->lower_x;
                field0c_val = primary_rec->state.field0C;
                if (original_short > primary_rec->origin_x + field0c_val) {
                    primary_rec->state.field0C =
                        (s16)(primary_rec->upper_x + field0c_val - original_short);
                }
                upper_x_val = (s16)*(u16 *)((s8 *)primary_rec + 0xC);
                field0c_upper = *(s16 *)((s8 *)primary_rec + 0x20);
                if (upper_x_val < *(s16 *)primary_rec + field0c_upper) {
                    *(s16 *)((s8 *)primary_rec + 0x20) =
                        (s16)((u16)*(s16 *)((s8 *)primary_rec + 8) +
                              field0c_upper - upper_x_val);
                }
                lower_y_val = primary_rec->lower_y;
                field0e_val = primary_rec->state.field0E;
                if (lower_y_val > primary_rec->origin_y + field0e_val) {
                    primary_rec->state.field0E =
                        (s16)(primary_rec->upper_y + field0e_val - lower_y_val);
                }
                upper_y_val = (s16)*(u16 *)((s8 *)primary_rec + 0xE);
                field0e_upper = *(s16 *)((s8 *)primary_rec + 0x22);
                if (upper_y_val < *(s16 *)((s8 *)primary_rec + 2) + field0e_upper) {
                    *(s16 *)((s8 *)primary_rec + 0x22) =
                        (s16)((u16)*(s16 *)((s8 *)primary_rec + 0xA) +
                              field0e_upper - upper_y_val);
                }
            }
            index++;
            primary_offset += 0x64;
        } while (index < D_801D07D4);
    }

    index = 0;
    if (D_801D07E0 != 0) {
        secondary_offset = 0;
        do {
            sec_entry = (SecondaryEntry *)(secondary_offset + D_801D07D8);
            pre_record = sec_entry->record;
            prev_frame = pre_record->core.state.selector.field_04;
            /* This call also reads the pointer at enclosing offset 0x90. */
            func_001F1218(&pre_record->core.state.update,
                          sec_entry->extent,
                          0,
                          0,
                          0);
            entry_addr = secondary_offset + D_801D07D8;
            post_record = ((SecondaryEntry *)entry_addr)->record;
            core = &post_record->core;
            /* KMC joins these identical flag tests after alias analysis.
             * This preserves the measured record/core copy at the join. */
            if (prev_frame == 0) {
                if (!(post_record->flags & 0x10)) {
                    goto next_entry;
                }
            } else {
                if (!(post_record->flags & 0x10)) {
                    goto next_entry;
                }
            }
            core_position = core->position;
            core_field0e = (s16)core->state.selector.field_0E;
            entry_ptr = (SecondaryEntry *)entry_addr;
            original_short = (s16)core_position;
            saved_field0e = core_field0e;
            total_position = core_position + core_field0e;
            /* Keep the existing late-joined sign checks: collapsing them
             * early coalesces the original-position copy in KMC. */
            if (post_record == 0) {
                if (0 <= total_position) {
                    goto next_entry;
                }
            } else {
                if (0 <= total_position) {
                    goto next_entry;
                }
            }
            current_frame = (s16)core->state.selector.field_04;
            if (current_frame != prev_frame) {
                reset_base = entry_ptr->reset_base;
                core->state.selector.field_0C = 0;
                core->state.selector.field_10 = 0;
                core->state.selector.field_0E = (s16)(reset_base - original_short);
                goto next_entry;
            }
            if (current_frame < ((SecondaryEntry *)entry_addr)->frame_limit) {
                saved_field0c = post_record->core.state.selector.field_0C;
                saved_field10 = post_record->core.state.selector.field_10;
                func_001F0E64(&post_record->core.state.selector,
                             current_frame +
                                 ((SecondaryEntry *)entry_addr)->frame_step);
                post_record->core.state.selector.field_0C = saved_field0c;
                post_record->core.state.selector.field_0E = saved_field0e;
                post_record->core.state.selector.field_10 = saved_field10;
            }
next_entry:
            index++;
            secondary_offset += 0xF8;
        } while (index < D_801D07E0);
    }

    func_001FF8E0();

    cmd_stream = g_battle_command_stream;
    timer_a = cmd_stream->field_82C;
    if (timer_a != 0) {
        timer_a--;
        cmd_stream->field_82C = timer_a;
        if (!(timer_a & 0xFF)) {
            D_801CEAA9 = 0;
        }
        cmd_stream = g_battle_command_stream;
    }

    timer_b = cmd_stream->field_82D;
    if (timer_b != 0) {
        timer_b--;
        cmd_stream->field_82D = timer_b;
        if (!(timer_b & 0xFF)) {
            D_801D0804 = 0;
            D_801D0806 = 0;
            D_801D0808 = 0;
            D_801D080A = 0;
            D_801D080C = 2;
            D_801D080D = 0;
            D_801D07FC = D_801D07F4;
            D_801D07FE = D_801D07F6;
            D_801D0800 = D_801D07F8;
            D_801D0802 = D_801D07FA;
        }
    }

    func_002013D0();
    return;
}
