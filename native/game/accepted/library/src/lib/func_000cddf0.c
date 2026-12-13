#include "game/army_org_window_calls.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_motion.h"
#include "game/character_equipment_preview.h"
#include "game/sound_channel_services.h"
#include "game/boot_archive_record.h"
#include "game/army_org_list_cursor.h"

#define FIELD(type, base, offset) (*(type *)((u8 *)(base) + (offset)))
#define WORK g_army_org_workspace
#define PHASE(base) FIELD(s16, base, 0x122)
#define STEP(base) FIELD(s16, base, 0x124)

extern u8 D_8019A45C[], D_8019A460[], D_8019A464[], D_8019A46C[], D_8019A498[];
extern u8 D_8019A4C4[], D_8019A4D0[], D_8019A528[], D_8019A538[];
extern ResourceArchiveTemplate D_8019A4DC;
extern u8 D_801939D4;
extern s32 D_801939DC;
extern s32 g_player_goth;
extern const u8 D_801EF3B8[];
extern SoundChannel D_800EB240, D_800EB290;

void army_org_draw_class_change_preview(s32 unused, s32 window_address, u8 page);
void army_org_draw_class_equipment_availability(s32 unused, s32 window_address, u8 layer);
void func_0009ed1c(void *unused, u8 *screen, s32 slot);
void army_org_draw_class_change_cost(void *unused, u8 *screen, s32 slot);
void army_org_draw_window_goth_balance(void *unused, u8 *screen, s32 slot);
void *resource_alloc(u32 requested);
void func_000BA2C0(s32 list_index, s32 selection);
void army_org_show_message_at(s32 a, u8 b);
u16 army_org_update_selection_list_flags(u8 list, u16 checks, u8 mode);
void army_org_create_selection_panel(void);
void army_org_push_menu_state(u16 a, u16 b, u16 c);
void func_000c4a40(void *object, s32 request);
s32 army_org_check_member_selection(u8 member, u16 checks, u8 mode);
void army_org_load_class_sprite(s32 resource_index, s32 grayscale);
void army_org_update_primary_selection(u8 a, u8 b);
void func_000d0150(u8 keep_previous);
void army_org_count_class_change_availability(void);
u8 *army_org_find_window(s32 id);
void army_org_copy_window_for_close(const void *source);
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *w, s16 *h);
void army_org_start_window_open(u8 *slot, s16 left, s16 top, s16 right, s16 bottom, s16 end_left, s16 end_top, s16 end_right, s16 end_bottom);
void army_org_close_window_by_id(s32 id);
s32 army_org_can_change_class(s32 member, s32 class_id);
s32 army_org_handle_class_grid_input(void);
s32 army_org_calc_class_change_equipment_cost(s32 character_index, s32 class_index);
void army_org_build_class_requirement_chart(s32 class_index);
void army_org_init_class_change_motion(ArmyOrgMotion *motion, float degrees, float velocity);
u16 army_org_get_stored_equipment_slot(s32 table_mode, u8 character_index, u8 slot);
int army_org_find_empty_equipment_inventory_slot(void);
s32 army_org_find_member_squad(s32 arg0);
void army_org_update_squad_item_capacity(s32 character_slot);
int army_org_get_squad_movement_type(int assignment_index);
s32 army_org_find_squad_legion(s32 arg0);
int func_000bd26c(int arg0);
void army_org_build_class_equipment_indices(void);
void army_org_prepare_member_sprite_preview(u16 member);
s32 army_org_mark_class_change_candidates(void);
void army_org_build_class_change_list(void);
void army_org_refresh_squad(u16 squad);
int army_org_calc_legion_field_0b(int arg0);
void army_org_ensure_action_window(void);
void army_org_set_window_start_bounds(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom);
void army_org_reset_menu_after_action(void);
void *resource_load_decompressed(u32 key);
void func_000b47fc(s16 x0, s16 y0, s16 x1, s16 y1, s16 *left, s16 *top, s16 *right, s16 *bottom);
void func_000cc460(void);
void *resource_free(void *pointer);

void func_000cddf0(void)
{
    u8 *clear_slots;
    u8 previous_movement;
    ArmyOrgLegion *legion;
    u8 *shift_work;
    s16 squad_index;
    u8 *cost_work;
    u8 *sequence;
    u8 *animation;
    u16 second_timer;
    s32 right;
    s32 first_message;
    s32 selection_message;
    s32 assigned_squad;
    s32 owner_legion;
    s32 member_index;
    s16 window_left;
    s16 window_top;
    s16 window_right;
    s16 window_bottom;
    s16 start_left;
    s16 start_top;
    s16 start_right;
    s16 start_bottom;
    s16 end_left;
    s16 end_top;
    s16 end_right;
    s16 end_bottom;
    u16 item, inventory_index;
    InventoryEntry *entry;
    CharacterRecord *character;
    s16 lower_edge;
    s16 closing_step;
    s16 phase;
    s16 upper_edge;
    s16 opening_step;
    s16 selection_step;
    s32 message_or_left;  /* The message and window paths share a KMC local. */
    s32 keep_previous;
    s32 selected_member;
    s32 index;
    s32 member_result;
    s32 class_result;
    s32 equipment_cost;
    s32 pending_cost;
    s32 cost;
    s32 equipment_offset;
    s32 updated_member;
    s32 message_id;
    s32 record_offset;
    s8 movement;
    u16 new_class;
    u16 requested_class;
    u16 timer;
    u16 buttons;
    u16 opening_class;
    u16 selected_class;
    u16 current_class;
    s32 member_cursor;
    u16 squad;
    u16 equipped;
    u16 next_class;
    u16 menu_id;
    u16 menu_mode;
    u8 *closing_window;
    u8 *opening_window;
    u8 *window;
    u8 initial_member;
    s32 old_class;
    u8 equipment_class;
    u8 class_member;
    u8 mapped_class;
    u8 related_class;
    u8 previous_class;
    u8 member;
    u8 reason;
    u8 secondary_class;
    u8 alternate_class;
    u8 primary_class;
    u8 *timer_state;
    u8 *first_reset;
    u8 *third_reset;
    u8 *next_step;
    u8 *refresh_state;
    u8 *first_slot;
    u8 *third_slot;
    u8 *scale_state;
    u8 *opening_flags;
    u8 *motion_state;
    u8 *second_reset;
    u8 *second_slot;
    u8 *opening;
    u8 *initial_list;
    u8 *closing;
    CharacterRecord *record;
    ArmyOrgSquad *assigned;
    u8 *first_row;
    u8 *second_row;
    u8 *saved_list;
    u8 *new_sequence;
    u8 *class_list;
    u8 *closing_list;
    u8 *restore_list;
    u8 *confirm_state;
    u8 *list_flags;
    u8 *counter_state;
    u8 *member_list;
    u8 *confirmation;
    u8 *change_flags;
    u8 *change_state;
    u8 *input_state;
    u8 *row_state;

    phase = PHASE(WORK);
    keep_previous = 0;

    switch (phase) {
    case 0:
        FIELD(void *, WORK, 0x64) = resource_load_decompressed(0x01DCBFC2);
        FIELD(void *, WORK, 0x80) = resource_load_decompressed(0x01E39C4E);
        FIELD(void *, WORK, 0x1ED0) = resource_alloc(0x210U);
        func_000cc460();
        initial_list = WORK;
        FIELD(u8, initial_list, 0x14D) = 1U;
        FIELD(u16, WORK, 0x130) = FIELD(u16, initial_list, 0x136) = 14;
        func_000BA2C0(0, 2);
        FIELD(s8, WORK, 0x60C) = 1;
        PHASE(WORK)++;
        army_org_show_message_at(0x50018, 1U);
        return;

    case 1:
        member_list = WORK;
        FIELD(s32, member_list, 0x10AC) = 0x309;
        FIELD(s16, member_list, 0x10C4) = 1;
        FIELD(s8, member_list, 0x10A9) = 8;
        army_org_update_selection_list_flags(0U, 0x1F7, 6);
        army_org_update_list_selection(0, 0U, 2U);
        army_org_create_selection_panel();
        input_state = WORK;
        PHASE(input_state)++;
        army_org_push_menu_state(0xAU, 0U, 0U);
        return;

    case 2:
        member_cursor = FIELD(u16, WORK, 0x18A);
        buttons = D_800E8100;
        member = member_cursor;
        initial_member = member & 0xFF;
        record = &g_player_character_records[initial_member].record;
        if (!(buttons & 0x1000)) {
            goto check_cancel;
        }
        if ((s16) member_cursor != 0xFF) {
            goto open_member_menu;
        }
        army_org_play_sound_effect(7);
        return;

    open_member_menu:
        D_801939D4 = (s8) member;
        func_000c4a40(WORK + 0x610, WORK[0x98] == 1);
        menu_id = 0xD;
        menu_mode = 1;
        army_org_push_menu_state(menu_id, menu_mode, 0U);
        return;

    check_cancel:
        if (!(buttons & 0x4000)) {
            goto check_accept;
        }
        army_org_play_sound_effect(1);
        PHASE(WORK) = 0x63;
        return;

    check_accept:
        first_message = 0;
        if (!(buttons & 0x8000)) {
            goto update_member_input;
        }
        member_result = army_org_check_member_selection(initial_member, 0x1F7U, 6U);

        switch (member_result) {
        default: break;

        case -1:
            FIELD(s8, WORK, 0x10A9) = 0;
            confirm_state = WORK;
            FIELD(s16, confirm_state, 0x10C4) = 0;
            PHASE(confirm_state) = 4;
            break;

        case 1:
            first_message = 0x35;
            break;

        case 3:
            secondary_class = record->secondary_class_id;
            if ((u32)(secondary_class - 0x24) < 3 || (u32)(secondary_class - 0x2A) < 14) {
                first_message = 0x37;
                break;
            }
            {
                army_org_play_sound_effect(7);
                army_org_load_class_sprite((s32) record->primary_class_id, 0);
                army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);
                break;
            }

        case 5:
            first_message = 0x26;
            break;

        case 6:
        case 7:
            first_message = 0x6D;
            break;

        case 2:
            first_message = 0x36;
            break;

        case 8:
            army_org_play_sound_effect(7);
            break;

        case 9:
            alternate_class = record->secondary_class_id;
            if ((u32)(alternate_class - 0x24) < 3 || (u32)(alternate_class - 0x2A) < 14) {
                first_message = 0x37;
                break;
            }
            if ((u32) (record->primary_class_id - 0x51) < 0x11U) {
                army_org_play_sound_effect(7);
                army_org_load_class_sprite((s32) record->primary_class_id, 0);
                army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);
                break;
            }
            first_message = 0x37;
            break;

        case 0:
        case 4:
            break;
        }
        message_id = first_message & 0xFFFF;
        if (message_id == 0) {
            return;
        }
        message_or_left = message_id | 0x40000;
        army_org_show_message_at(message_or_left, 1U);
        return;

    update_member_input:
        army_org_update_primary_selection(0U, 0U);
        return;

    case 3:
        keep_previous++;
        PHASE(WORK)++;
        /* fall through */

    case 4:
        func_000d0150(keep_previous & 0xFF);
        army_org_count_class_change_availability();
        opening_window = army_org_find_window(0);
        army_org_copy_window_for_close(opening_window);
        army_org_get_selection_panel_bounds(&window_left, &window_top, &window_right, &window_bottom);
        upper_edge = (u16) window_top + 0xA8;
        lower_edge = (u16) window_bottom + 0xA8;
        window_bottom = lower_edge;
        window_top = upper_edge;
        func_000b47fc(window_left, upper_edge, window_right, lower_edge, &start_left, &start_top,
            &start_right, &start_bottom);
        army_org_start_window_open(opening_window, start_left, start_top, start_right, start_bottom, window_left,
            window_top, window_right, window_bottom);
        saved_list = WORK;
        FIELD(s32, opening_window, 8) = 0;
        FIELD(u16, saved_list, 0x13C) = (u16) FIELD(u16, saved_list, 0x13A);
        FIELD(u16, saved_list, 0x13E) = (u16) FIELD(u16, saved_list, 0x134);
        FIELD(s16, saved_list, 0x140) = (s16) FIELD(u8, saved_list, 0x14D);
        FIELD(u16, saved_list, 0x1A2) = (u16) FIELD(u16, saved_list, 0x19A);
        FIELD(u16, saved_list, 0x1A0) = (u16) FIELD(u16, saved_list, 0x198);
        army_org_close_window_by_id(0x11);
        goto advance_phase;

    case 5:
        army_org_open_animated_window(8U, 0xAU, army_org_draw_class_equipment_availability, 0x120, 0x18, 0x128, 0x20, 0xF4, 0x2E, 0x128, 0x6C);
        army_org_open_animated_window(7U, 0xAU, (ArmyOrgWindowCallback)func_0009ed1c, 0x120, 0x18, 0x128, 0x20, 0x98, 0x18,
            0x128, 0x2E);
        army_org_open_animated_window(9U, 0xAU, (ArmyOrgWindowCallback)army_org_draw_class_change_cost, 0x120, 0x18, 0x128, 0x20, 0xE8, 0x6A,
            0x128, 0x7E);
        army_org_open_animated_window(0xAU, 0xAU, (ArmyOrgWindowCallback)army_org_draw_window_goth_balance, 0x120, 0x18, 0x128, 0x20, 0xD2,
            0xA0, 0x128, 0xB4);
        army_org_open_animated_window(0xBU, 8U, army_org_draw_class_change_preview, 0x10, 0x18, 0x20, 0x20, 0x10, 0x52, 0x58, 0xA2);
        first_slot = WORK;
        FIELD(u8, first_slot, 0x1E3F) = 0x80;
        second_slot = WORK;
        FIELD(s32, first_slot, 0x1E30) = (u32)D_8019A45C;
        FIELD(u8, second_slot, 0x1E4F) = 0x80;
        third_slot = WORK;
        FIELD(s32, second_slot, 0x1E40) = (u32)D_8019A460;
        FIELD(u8, third_slot, 0x1E5F) = 0x80;
        clear_slots = WORK;
        FIELD(s32, third_slot, 0x1E50) = (u32)D_8019A464;
        FIELD(s8, clear_slots, 0x1E6F) = 0;
        FIELD(s8, WORK, 0x1E7F) = 0;
        FIELD(s8, WORK, 0x1E8F) = 0;
        FIELD(s8, WORK, 0x1E9F) = 0;
        army_org_find_window(7)[0xF0] = 7;
        army_org_find_window(8)[0xF0] = 7;
        army_org_find_window(9)[0xF0] = 0xD;
        FIELD(s8, WORK, 0x10A9) = 0;
        FIELD(s16, WORK, 0x10C4) = 0;
        army_org_play_sound_effect(0x16);
        list_flags = WORK;
        FIELD(u8, list_flags, 0x5E5) = 0U;
        scale_state = WORK;
        FIELD(u16, list_flags, 0x130) = (u16) (FIELD(u16, list_flags, 0x130) | 0x400);
        FIELD(float, scale_state, 0x24F8) = 0.1f;
        STEP(scale_state) = 0;
        PHASE(scale_state)++;
        return;

    case 6:
        opening = WORK;
        opening_step = STEP(opening);

        switch (opening_step) {
        case 0: break;

        case 1: goto expand_list;

        case 2:
        default: return;
        }
        FIELD(float, opening, 0x24F8) = (float) (FIELD(float, opening, 0x24F8) * 1.19f);
        if (!(FIELD(float, opening, 0x24F8) > 5.0f)) {
            return;
        }
        FIELD(s8, opening, 0x88) = 2;
        opening_flags = WORK;
        FIELD(float, opening, 0x24F8) = 2.3f;
        FIELD(s8, opening_flags, 0x60A) = 1;
        counter_state = WORK;
        FIELD(u16, opening_flags, 0x130) = 0x500U;
        FIELD(u8, counter_state, 0x5E5) = (u8) (FIELD(u8, counter_state, 0x5E5) + 1);
        goto advance_step;

    expand_list:
        FIELD(float, opening, 0x24F8) = (float) (FIELD(float, opening, 0x24F8) * 1.09f);
        if (!(FIELD(float, opening, 0x24F8) > 8.0f)) {
            return;
        }
        opening_class = FIELD(u16, opening, 0x5E8);
        FIELD(s32, opening, 0x10AC) = 0x309;
        FIELD(float, opening, 0x24F8) = 8.0f;
        FIELD(s16, opening, 0x10C4) = 1;
        if (opening_class == FIELD(u8, opening, 0x5EC)) {
            goto disable_selection;
        }
        if (army_org_can_change_class((s32) FIELD(u8, opening, 0x18B), opening_class & 0xFF) & 0xFF) {
            goto enable_selection;
        }

    disable_selection:
        FIELD(s8, WORK, 0x10A8) = 1;
        goto begin_selection;

    enable_selection:
        FIELD(s8, WORK, 0x10A8) = 0;

    begin_selection:
        STEP(WORK) = 0;
        PHASE(WORK)++;
        return;

    case 7:
        member = FIELD(u8, WORK, 0x18B);
        selection_step = STEP(WORK);
        previous_class = FIELD(u8, WORK, 0x5E9);
        animation = WORK + 0x1E50;

        switch (selection_step) {
        default: return;

        case 11: goto advance_step;

        case 0:
            switch ((u16)army_org_handle_class_grid_input()) {
            case 1: selection_message = 0; goto check_class;

            case 2: goto leave_selection;

            case 3: goto open_class_menu;

            default: goto check_class_cursor;
            }

        check_class:
            member = FIELD(u8, WORK, 0x18B);
            class_member = member & 0xFF;
            record = &g_player_character_records[class_member].record;
            class_result = army_org_check_member_selection(class_member, 0x1F7U, 6U);

            switch (class_result) {
            default: break;

            case -1:
                selected_class = FIELD(u16, WORK, 0x5E8);
                if (selected_class == FIELD(u8, WORK, 0x5EC)) {
                    goto same_class;
                }
                goto check_eligibility;

            same_class:
                message_or_left = 0x40038;
                goto show_reason;

            check_eligibility:
                if (army_org_can_change_class(member & 0xFF, selected_class & 0xFF) & 0xFF) {
                    goto check_previous_class;
                }
                reason = FIELD(u8, WORK, 0x5ED);

                switch (reason) {
                default: goto other_reason;

                case 1:
                    message_or_left = 0x40037;
                    goto show_reason;

                case 2:
                    message_or_left = 0x4006B;
                    goto show_reason;

                case 3:
                    message_or_left = 0x40005;
                    goto show_reason;

                case 4:
                    message_or_left = 0x4003B;
                    goto show_reason;

                case 5:
                    message_or_left = 0x4007B;
                    goto show_reason;
                }

            other_reason:
                message_or_left = 0x40039;

            show_reason:
                army_org_show_message_at(message_or_left, 1U);
                break;

            check_previous_class:
                primary_class = record->primary_class_id;
                mapped_class = D_801EF3B8[primary_class];
                related_class = record->secondary_class_id;
                if (mapped_class == 0) {
                    goto check_requested_class;
                }
                if (g_class_records[primary_class].related_class_id != related_class) {
                    goto check_requested_class;
                }
                related_class = mapped_class;

            check_requested_class:
                requested_class = FIELD(u16, WORK, 0x5E8);
                if (((requested_class == 0x26) | (requested_class == 0x2B)) != 0) {
                    goto advance_confirmation;
                }
                selected_member = member & 0xFF;
                if (requested_class != 0x2C) {
                    goto check_related_class;
                }

            advance_confirmation:
                STEP(WORK)++;
                army_org_show_message_at(0x4006C, 1U);
                break;

            check_related_class:
                if (army_org_can_change_class(selected_member, (s32) related_class) & 0xFF) {
                    goto check_equipment_cost;
                }
                STEP(WORK)++;
                army_org_show_message_at(0x4006C, 1);
                break;

            check_equipment_cost:
                equipment_cost = army_org_calc_class_change_equipment_cost(selected_member,
                    (s32) FIELD(u8, WORK, 0x5E9));
                if (equipment_cost == 0) {
                    goto apply_without_cost;
                }
                D_801939DC = equipment_cost;
                STEP(WORK) = 2;
                army_org_show_message_at(0x4003C, 1);
                break;

            apply_without_cost:
                STEP(WORK) = 3;
                break;

            case 1:
                selection_message = 0x35;
                break;

            case 5:
                selection_message = 0x26;
                break;

            case 2:
                selection_message = 0x36;
                break;

            case 8:
                army_org_play_sound_effect(7);
                break;

            case 9:
                if ((u32) (record->primary_class_id - 0x51) >= 0x11U) {
                    goto reject_class;
                }
                /* fall through */

            case 3:
                army_org_play_sound_effect(7);
                army_org_load_class_sprite((s32) record->primary_class_id, 0);
                army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);
                break;

            case 6:
            case 7:

            reject_class:
                selection_message = 0x37;

            case 0:
            case 4:
                break;
            }
            if (selection_message == 0) {
                return;
            }
            message_or_left = selection_message | 0x40000;
            army_org_show_message_at(message_or_left, 1U);
            return;

        leave_selection:
            army_org_play_sound_effect(0x17);
            goto advance_phase;

        open_class_menu:
            FIELD(s8, WORK, 0x60D) = 1;
            FIELD(u8, WORK, 0x98) = 0U;
            func_000c4a40(WORK + 0x610, 8);
            menu_id = 0xD;
            menu_mode = 1;
            goto set_menu;

        check_class_cursor:
            if (previous_class == FIELD(u8, WORK, 0x5E9)) {
                return;
            }
            army_org_play_sound_effect(0x2E2);
            army_org_build_class_requirement_chart((s32) FIELD(u8, WORK, 0x5E9));
            army_org_count_class_change_availability();
            current_class = FIELD(u16, WORK, 0x5E8);
            if (current_class == FIELD(u8, WORK, 0x5EC)) {
                FIELD(s8, WORK, 0x10A8) = 1;
                return;
            }
            if (army_org_can_change_class(member & 0xFF, current_class & 0xFF) & 0xFF) {
                goto mark_available;
            }
            FIELD(s8, WORK, 0x10A8) = 1;
            return;

        mark_available:
            FIELD(s8, WORK, 0x10A8) = 0;
            return;

        case 1:
            confirmation = WORK;
            if (FIELD(u8, confirmation, 0x9B) == 0) {
                pending_cost = army_org_calc_class_change_equipment_cost((s32) FIELD(u8, confirmation, 0x18B), (s32) FIELD(u8, confirmation, 0x5E9));
                if (pending_cost == 0) {
                    goto skip_cost_prompt;
                }
                D_801939DC = pending_cost;
                STEP(WORK)++;
                army_org_show_message_at(0x4003C, 1U);
                return;

            skip_cost_prompt:
                STEP(WORK) = 3;
                FIELD(u8, WORK, 0xA0) = (u8) (FIELD(u8, WORK, 0xA0) | 0x80);
                return;
            } else {
                STEP(confirmation) = 0;
                goto restore_menu;
            }

        case 2:
            if (FIELD(u8, WORK, 0x9B) == 0) {
                goto confirm_change;
            }
            STEP(WORK) = 0;
            goto restore_menu;

        confirm_change:
            STEP(WORK)++;
            FIELD(u8, WORK, 0xA0) = (u8) (FIELD(u8, WORK, 0xA0) | 0x80);
            army_org_push_menu_state(0xAU, 0U, 0U);
            return;

        restore_menu:
            menu_id = 0xA;
            menu_mode = 0;

        set_menu:
            army_org_push_menu_state(menu_id, menu_mode, 0U);
            return;

        case 3:
            FIELD(s8, WORK, 0x10A9) = 0;
            change_flags = WORK;
            FIELD(u8, change_flags, 0xA0) = (u8) (FIELD(u8, change_flags, 0xA0) | 0x80);
            cost_work = WORK;
            FIELD(s16, change_flags, 0x10C4) = 0;
            cost = army_org_calc_class_change_equipment_cost(member & 0xFF, (s32) FIELD(u8, cost_work, 0x5E9));
            if (cost == 0) {
                goto start_motion;
            }
            {
                s32 *goth = &g_player_goth;
                *goth -= cost;
            }

        start_motion:
            army_org_play_sound_effect(0x277);
            change_state = WORK;
            FIELD(u8, change_state, 0x1E5F) = 0x80;
            motion_state = WORK;
            FIELD(s32, change_state, 0x1E50) = (u32)D_8019A46C;
            army_org_init_class_change_motion((ArmyOrgMotion *)(motion_state + 0x1ED4), 45.0f, 175.0f);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1EE8), 38.0f, 125.0f);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1EFC), 41.0f, 125.0f);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1F10), 40.0f, 135.0f);
            motion_state = WORK;
            FIELD(u16, motion_state, 0x12E) = 4U;
            STEP(motion_state)++;
            return;

        case 4:
            if (FIELD(u16, WORK, 0x12E) != 0) {
                return;
            }
            func_0003fb94(&D_800EB240, 0x275);
            goto advance_step;

        case 5:
            index = 3;
            if (FIELD(u8, animation, 0xA) == 0) {
                return;
            }
            sequence = D_8019A528;
            row_state = WORK;
            FIELD(u16, row_state, 0x12E) = 0x14U;
            FIELD(s8, row_state, 0x60C) = 0;
            do {
                first_row = WORK + index * 16;
                FIELD(s32, first_row, 0x1E30) = (u32)sequence;
                FIELD(u8, first_row, 0x1E3F) = 0x80;
                index++;
            } while (index < 7);
            goto advance_step;

        case 6:
            if (FIELD(u16, WORK, 0x12E) != 0) {
                return;
            }
            FIELD(u16, WORK, 0x12E) = 0xFU;
            STEP(WORK)++;
            return;

        case 7:
            window = army_org_find_window(0xB);
            timer_state = WORK;
            timer = FIELD(u16, timer_state, 0x12E);
            if (timer == 0) {
                goto reset_rows;
            }
            message_or_left = FIELD(s32, window, 0xC);
            if (timer & 1) {
                message_or_left += 2;
            } else {
                message_or_left -= 2;
            }
            shift_work = WORK;
            /* The one-iteration scope keeps the window pointer live in KMC.
             * Read the timer before the volatile right edge to preserve load order. */
            do {
                FIELD(s32, window, 0xC) = message_or_left;
            } while (0);
            second_timer = FIELD(u16, shift_work, 0x12E);
            right = FIELD(volatile s32, window, 0x14);
            FIELD(volatile s32, window, 0x14) = right + (second_timer & 1 ? 2 : -2);
            return;

        reset_rows:
            FIELD(s8, timer_state, 0x1E6F) = 0;
            FIELD(s8, WORK, 0x1E7F) = 0;
            FIELD(s8, WORK, 0x1E8F) = 0;
            FIELD(s8, WORK, 0x1E9F) = 0;
            first_reset = WORK;
            FIELD(u8, first_reset, 0x1E3F) = 0x80;
            second_reset = WORK;
            FIELD(s32, first_reset, 0x1E30) = (u32)D_8019A4C4;
            FIELD(u8, second_reset, 0x1E4F) = 0x80;
            third_reset = WORK;
            FIELD(s32, second_reset, 0x1E40) = (u32)D_8019A4D0;
            FIELD(u8, third_reset, 0x1E5F) = 0x80;
            row_state = WORK;
            FIELD(s32, third_reset, 0x1E50) = (u32)&D_8019A4DC;
            STEP(row_state)++;
            return;

        case 8:
            index = 3;
            if (FIELD(u8, animation, 0xA) == 0) {
                return;
            }
            do {
                second_row = WORK + index * 16;
                FIELD(s32, second_row, 0x1E30) = (u32)D_8019A538;
                FIELD(u8, second_row, 0x1E3F) = 0x80;
                index++;
            } while (index < 7);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1ED4), 100.0f, 125.0f);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1EE8), 81.0f, 100.0f);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1EFC), 108.0f, 93.0f);
            army_org_init_class_change_motion((ArmyOrgMotion *)(WORK + 0x1F10), 78.0f, 100.0f);
            next_step = WORK;
            FIELD(u16, next_step, 0x12E) = 3U;
            STEP(next_step)++;
            return;

        case 9:
            if (FIELD(u16, WORK, 0x12E) != 1) {
                goto update_equipment;
            }
            func_0003fb94(&D_800EB290, 0x276);

        update_equipment:
            index = 0;
            if (FIELD(u8, animation, 0xA) != 2) {
                return;
            }
            member = FIELD(u8, WORK, 0x18B);
            character = &g_player_character_records[member].record;
            for (index = 0; index < 4; index++) {
                item = army_org_get_stored_equipment_slot(0, member, index + 1);
                if (item) {
                    inventory_index = inventory_find_equipment_index(item);
                    g_equipment_inventory[inventory_index].equipped_count--;
                }
                item = g_army_org_default_equipment_getters[index](character->primary_class_id,
                    character->secondary_class_id);
                if (item) {
                    inventory_index = inventory_find_equipment_index(item);
                    g_equipment_inventory[inventory_index].equipped_count--;
                }
            }
            old_class = character->primary_class_id;
            character->equipment_slot_3 = 0;
            character->equipment_slot_2 = 0;
            character->equipment_slot_1 = 0;
            character->equipment_slot_0 = 0;
            related_class = g_class_records[old_class].related_class_id;
            if (related_class == 0) {
                goto set_primary_class;
            }
            next_class = FIELD(u16, WORK, 0x5E8);
            if (next_class == D_801EF3B8[old_class]) {
                character->secondary_class_id = related_class;
                goto equip_defaults;
            }
            character->secondary_class_id = (u8) next_class;
            goto equip_defaults;

        set_primary_class:
            character->primary_class_id = (u8) FIELD(u16, WORK, 0x5E8);
            character->secondary_class_id = (u8) FIELD(u16, WORK, 0x5E8);

        equip_defaults:
            for (index = 0; index < 4; index++) {
                equipment_class = WORK[0x5E9];
                item = g_army_org_default_equipment_getters[index](equipment_class, equipment_class);
                if (item) {
                    inventory_index = inventory_find_equipment_index(item);
                    if (inventory_index == EQUIPMENT_INVENTORY_NOT_FOUND) {
                        inventory_index = army_org_find_empty_equipment_inventory_slot();
                        entry = &g_equipment_inventory[inventory_index];
                        entry->equipment_id = item;
                        entry->equipped_count = 0;
                        entry->total_count = 0;
                    }
                    entry = &g_equipment_inventory[inventory_index];
                    if (entry->equipped_count < entry->total_count) {
                        entry->equipped_count++;
                    } else {
                        entry->equipped_count++;
                        entry->total_count++;
                    }
                }
            }
            member_index = member & 0xFF;
            if (!(ARMY_ORG_WORKSPACE->members[member_index].flags & 8)) {
                goto refresh_equipment;
            }
            assigned_squad = army_org_find_member_squad(member_index) & 0xFF;
            army_org_update_squad_item_capacity(assigned_squad);
            previous_movement = army_org_get_squad_movement_type(assigned_squad);
            assigned = &ARMY_ORG_WORKSPACE->squads[assigned_squad];
            movement = army_org_get_squad_movement_type(assigned_squad);
            assigned->field_1D = movement;
            if (previous_movement == (u8)movement) {
                goto refresh_equipment;
            }
            if (!(assigned->flags & 8)) {
                goto refresh_equipment;
            }
            owner_legion = army_org_find_squad_legion(assigned_squad) & 0xFF;
            ARMY_ORG_WORKSPACE->legions[owner_legion].field_0A = func_000bd26c(owner_legion);

        refresh_equipment:
            army_org_build_class_equipment_indices();
            army_org_count_class_change_availability();
            new_sequence = WORK;
            FIELD(u8, new_sequence, 0x1E5F) = 0x80;
            next_step = WORK;
            FIELD(s32, new_sequence, 0x1E50) = (u32)D_8019A498;
            STEP(next_step)++;
            return;

        case 10:
            army_org_prepare_member_sprite_preview(FIELD(u16, WORK, 0x18A));
            FIELD(s8, WORK, 0x60C) = 1;
            goto advance_step;

        case 12:
            index = 0;
            if (FIELD(u8, animation, 0xA) == 0) {
                return;
            }
            record_offset = 0x30;

        clear_row:
            FIELD(s8, WORK + record_offset, 0x1E3F) = 0;
            index += 1;
            FIELD(s8, WORK + record_offset, 0x1E3D) = 0;
            record_offset += 0x10;
            if (index < 4) {
                goto clear_row;
            }
            index = 0;
            FIELD(u8, WORK, 0x5EC) = (u8) FIELD(u16, WORK, 0x5E8);

        read_equipment:
            equipped = army_org_get_character_equipment(0, member & 0xFF, (u8)(index + 1));
            equipment_offset = index * 2;
            index++;
            FIELD(u16, WORK + equipment_offset, 0x1BFE) = equipped;
            if (index < 4) {
                goto read_equipment;
            }
            new_class = FIELD(u16, WORK, 0x5E8);
            if (((new_class == 0x26) | (new_class == 0x2B)) != 0) {
                goto finish_class;
            }
            if (new_class != 0x2C) {
                goto rebuild_class_list;
            }

        finish_class:
            army_org_mark_class_change_candidates();
            PHASE(WORK)++;
            army_org_play_sound_effect(0x17);

        rebuild_class_list:
            army_org_build_class_change_list();
            class_list = WORK;
            FIELD(s8, class_list, 0x10A8) = 1;
            refresh_state = WORK;
            FIELD(s32, class_list, 0x10AC) = 0x309;
            FIELD(s16, class_list, 0x10C4) = 1;
            updated_member = member & 0xFF;
            STEP(refresh_state) = 0;
            if (!(((ArmyOrgWorkspace *)refresh_state)->members[updated_member].flags & 8)) {
                goto finish_refresh;
            }
            squad_index = (u8)army_org_find_member_squad(updated_member);
            squad = squad_index & 0xFFFF;
            if (squad == 0xFF) {
                goto finish_refresh;
            }
            army_org_refresh_squad(squad);
            if (!(ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
                goto finish_refresh;
            }
            index = army_org_find_squad_legion(squad_index) & 0xFF;
            if (index == 0xFF) {
                goto finish_refresh;
            }
            legion = &ARMY_ORG_WORKSPACE->legions[index];
            legion->field_0A = func_000bd26c(index);
            legion->field_0B = army_org_calc_legion_field_0b(index);

        finish_refresh:
            FIELD(u8, WORK, 0xA0) = (u8) (FIELD(u8, WORK, 0xA0) & 0x7F);
            return;
        }

    case 8:
        army_org_close_window_by_id(8);
        army_org_close_window_by_id(7);
        army_org_close_window_by_id(9);
        army_org_close_window_by_id(0xA);
        army_org_close_window_by_id(0xB);
        army_org_ensure_action_window();
        FIELD(u8, WORK, 0x5E5) = 1U;
        STEP(WORK) = 0;
        if (FIELD(s32, WORK, 0x78) != 0) {
            goto restore_member_list;
        }
        FIELD(s32, WORK, 0x1BD4) = 0x1F;
        PHASE(WORK) = 8;
        return;

    restore_member_list:
        army_org_update_selection_list_flags(0U, 0x1F7, 6);

    advance_phase:
        PHASE(WORK)++;
        return;

    case 9:
        closing = WORK;
        closing_step = STEP(closing);
        if (closing_step == 0) {
            goto close_list;
        }
        if (closing_step == 1) {
            goto finish_closing;
        }
        return;

    close_list:
        FIELD(float, closing, 0x24F8) *= 0.95f;
        if (!(FIELD(float, closing, 0x24F8) < 2.0f)) {
            return;
        }
        FIELD(s8, closing, 0x88) = 1;
        closing_list = WORK;
        FIELD(u16, closing_list, 0x130) = 0x40EU;
        FIELD(s32, closing_list, 0x10AC) = 0x309;
        FIELD(s16, closing_list, 0x10C4) = 1;
        FIELD(s8, closing_list, 0x10A9) = 8;
        army_org_get_selection_panel_bounds(&end_left, &end_top, &end_right, &end_bottom);
        closing_window = army_org_find_window(0);
        army_org_start_window_open(closing_window, FIELD(s16, closing_window, 0xE), FIELD(s16, closing_window, 0x12),
            FIELD(s16, closing_window, 0x16), FIELD(s16, closing_window, 0x1A), end_left, end_top,
            end_right, end_bottom);
        army_org_set_window_start_bounds(closing_window, (s32) end_left, (s32) end_top, (s32) end_right, (s32) end_bottom);

    advance_step:
        FIELD(u16, WORK, 0x124) = (u16) (FIELD(u16, WORK, 0x124) + 1);
        return;

    finish_closing:
        FIELD(float, closing, 0x24F8) = (float) (FIELD(float, closing, 0x24F8) * 1.19f);
        if (!(FIELD(float, closing, 0x24F8) > 14.0f)) {
            return;
        }
        FIELD(s8, closing, 0x609) = 0;
        restore_list = WORK;
        FIELD(u16, closing, 0x130) = (u16) (FIELD(u16, closing, 0x130) & 0xFBFF);
        PHASE(restore_list) = 2;
        FIELD(s32, restore_list, 0x10AC) = 0x309;
        FIELD(s16, restore_list, 0x10C4) = 1;
        return;

    case 99:
        FIELD(u16, WORK, 0x130) = (u16) (FIELD(u16, WORK, 0x130) & 0xFBFF);
        resource_free(FIELD(void *, WORK, 0x1ED0));
        resource_free(FIELD(void *, WORK, 0x80));
        resource_free(FIELD(void *, WORK, 0x64));
        army_org_reset_menu_after_action();
        return;

    default:
        return;
    }
}
