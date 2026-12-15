/*
 * Check class eligibility and preview equipment costs for the selected member.
 * Charge Goth, apply the class and equipment changes during the animation,
 * then refresh the affected squad and class list.
 */
#include "game/army_org_window_calls.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_motion.h"
#include "game/character_equipment_preview.h"
#include "game/sound_channel_services.h"
#include "game/boot_archive_record.h"
#include "game/army_org_list_cursor.h"
#include "game/combat_draw.h"
#include "game/sprite_sequence.h"

typedef struct {
    u8 pad_000[0x64];
    void *class_assets;
    u8 pad_068[0x78 - 0x68];
    s32 menu_selection;
    u8 pad_07C[4];
    void *requirements;
    u8 pad_084[4];
    s8 tile;
    u8 pad_089[0x98 - 0x89];
    u8 field_98;
    u8 pad_099[2];
    u8 dialog_result;
    u8 pad_09C[4];
    u8 flags_A0;
    u8 pad_0A1[0x122 - 0xA1];
    s16 phase, step;
    u8 pad_126[0x12E - 0x126];
    u16 timer, display_flags;
    u8 pad_132[2];
    ArmyOrgSelectionCursor list;
    u8 pad_154[0x18A - 0x154];
    u16 member;
    u8 pad_18C[0x198 - 0x18C];
    u16 legion_slot, formation_slot;
    u8 pad_19C[4];
    u16 previous_legion_slot, previous_formation_slot;
    u8 pad_1A4[0x5E5 - 0x1A4];
    u8 field_5E5;
    u8 pad_5E6[2];
    u16 selected_class;
    u8 pad_5EA[2];
    u8 current_class, class_error;
    u8 pad_5EE[0x609 - 0x5EE];
    s8 field_609, reset_lerp;
    u8 pad_60B;
    s8 show_member_sprite, field_60D;
    u8 pad_60E[2];
    u8 point_list[0x40];
    u8 pad_650[0x10A8 - 0x650];
    s8 indicator_flag, field_10A9;
    u8 pad_10AA[2];
    s32 field_10AC;
    u8 pad_10B0[0x10C4 - 0x10B0];
    s16 preview_open;
    u8 pad_10C6[0x1BD4 - 0x10C6];
    s32 action;
    u8 pad_1BD8[0x1E30 - 0x1BD8];
    SpriteSequence sprites[10];
    CombatDrawVertex *vertices;
    ArmyOrgMotion motion[4];
    u8 pad_1F24[0x24F8 - 0x1F24];
    float scale;
} ClassChangeMenu;

/* KMC indexes the workspace before applying the equipment field displacement.
 * This view only needs halfword alignment for the four consecutive slots. */
typedef struct {
    u8 pad_000[0x1BFE];
    u16 id;
} ClassEquipmentSlot;

#define WORK ((ClassChangeMenu *)g_army_org_workspace)

extern const SpriteCommand D_8019A45C[], D_8019A460[], D_8019A464[], D_8019A46C[], D_8019A498[];
extern const SpriteCommand D_8019A4C4[], D_8019A4D0[], D_8019A528[], D_8019A538[];
extern const SpriteCommand D_8019A4DC[];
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
s32 army_org_find_member_squad(s32 member_index);
void army_org_update_squad_item_capacity(s32 character_slot);
int army_org_get_squad_movement_type(int assignment_index);
s32 army_org_find_squad_legion(s32 squad_index);
int func_000bd26c(int legion_index);
void army_org_build_class_equipment_indices(void);
void army_org_prepare_member_sprite_preview(u16 member);
s32 army_org_mark_class_change_candidates(void);
void army_org_build_class_change_list(void);
void army_org_refresh_squad(u16 squad);
int army_org_calc_legion_field_0b(int legion_index);
void army_org_ensure_action_window(void);
void army_org_set_window_start_bounds(u8 *slot, s32 left, s32 top, s32 right, volatile s32 bottom);
void army_org_reset_menu_after_action(void);
void *resource_load_decompressed(u32 key);
void func_000b47fc(s16 x0, s16 y0, s16 x1, s16 y1, s16 *left, s16 *top, s16 *right, s16 *bottom);
void func_000cc460(void);
void *resource_free(void *pointer);

void func_000cddf0(void)
{
    ClassChangeMenu *clear_slots;
    u8 previous_movement;
    ArmyOrgLegion *legion;
    ClassChangeMenu *shift_work;
    s16 squad_index;
    ClassChangeMenu *cost_work;
    const SpriteCommand *sequence;
    SpriteSequence *animation;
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
    s32 updated_member;
    s32 message_id;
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
    s32 equipment_offset;
    u16 equipped;
    u16 next_class;
    u16 menu_id;
    u16 menu_mode;
    u8 *closing_window;
    u8 *opening_window;
    ArmyOrgWindow *window;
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
    ClassChangeMenu *timer_state;
    ClassChangeMenu *first_reset;
    ClassChangeMenu *third_reset;
    ClassChangeMenu *next_step;
    ClassChangeMenu *refresh_state;
    ClassChangeMenu *first_slot;
    ClassChangeMenu *third_slot;
    ClassChangeMenu *scale_state;
    ClassChangeMenu *opening_flags;
    ClassChangeMenu *motion_state;
    ClassChangeMenu *second_reset;
    ClassChangeMenu *second_slot;
    ClassChangeMenu *opening;
    ClassChangeMenu *initial_list;
    ClassChangeMenu *closing;
    CharacterRecord *record;
    ArmyOrgSquad *assigned;
    ClassChangeMenu *first_row;
    ClassChangeMenu *second_row;
    ClassChangeMenu *saved_list;
    ClassChangeMenu *new_sequence;
    ClassChangeMenu *class_list;
    ClassChangeMenu *closing_list;
    ClassChangeMenu *restore_list;
    ClassChangeMenu *confirm_state;
    ClassChangeMenu *list_flags;
    ClassChangeMenu *counter_state;
    ClassChangeMenu *member_list;
    ClassChangeMenu *confirmation;
    ClassChangeMenu *change_flags;
    ClassChangeMenu *change_state;
    ClassChangeMenu *input_state;
    ClassChangeMenu *row_state;

    phase = WORK->phase;
    keep_previous = 0;

    switch (phase) {
    case 0:
        WORK->class_assets = resource_load_decompressed(0x01DCBFC2);
        WORK->requirements = resource_load_decompressed(0x01E39C4E);
        WORK->vertices = resource_alloc(33 * sizeof(CombatDrawVertex));
        func_000cc460();
        initial_list = WORK;
        initial_list->list.mode = 1U;
        WORK->display_flags = initial_list->list.active = 14;
        func_000BA2C0(0, 2);
        WORK->show_member_sprite = 1;
        WORK->phase++;
        army_org_show_message_at(0x50018, 1U);
        return;

    case 1:
        member_list = WORK;
        member_list->field_10AC = 0x309;
        member_list->preview_open = 1;
        member_list->field_10A9 = 8;
        army_org_update_selection_list_flags(0U, 0x1F7, 6);
        army_org_update_list_selection(0, 0U, 2U);
        army_org_create_selection_panel();
        input_state = WORK;
        input_state->phase++;
        army_org_push_menu_state(0xAU, 0U, 0U);
        return;

    case 2:
        member_cursor = WORK->member;
        buttons = D_800E8100;
        member = member_cursor;
        initial_member = member & 0xFF;
        record = &g_player_character_records[initial_member].record;
        if (buttons & 0x1000) {
            if ((s16)member_cursor == 0xFF) {
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D4 = (s8) member;
            func_000c4a40(WORK->point_list, WORK->field_98 == 1);
            menu_id = 0xD;
            menu_mode = 1;
            army_org_push_menu_state(menu_id, menu_mode, 0U);
            return;
        }
        if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            WORK->phase = 0x63;
            return;
        }

        first_message = 0;
        if (buttons & 0x8000) {
            member_result = army_org_check_member_selection(initial_member, 0x1F7U, 6U);

            switch (member_result) {
            default: break;

            case -1:
                WORK->field_10A9 = 0;
                confirm_state = WORK;
                confirm_state->preview_open = 0;
                confirm_state->phase = 4;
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
                army_org_play_sound_effect(7);
                army_org_load_class_sprite((s32) record->primary_class_id, 0);
                army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);
                break;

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
        }
        army_org_update_primary_selection(0U, 0U);
        return;

    case 3:
        keep_previous++;
        WORK->phase++;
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
        ((ArmyOrgWindow *)opening_window)->pending = 0;
        saved_list->list.previous_cursor = saved_list->list.cursor;
        saved_list->list.previous_page = saved_list->list.page;
        saved_list->list.previous_mode = saved_list->list.mode;
        saved_list->previous_formation_slot = saved_list->formation_slot;
        saved_list->previous_legion_slot = saved_list->legion_slot;
        army_org_close_window_by_id(0x11);
        WORK->phase++;
        return;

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
        first_slot->sprites[0].flags = 0x80;
        second_slot = WORK;
        first_slot->sprites[0].commands = (const SpriteCommand *)D_8019A45C;
        second_slot->sprites[1].flags = 0x80;
        third_slot = WORK;
        second_slot->sprites[1].commands = (const SpriteCommand *)D_8019A460;
        third_slot->sprites[2].flags = 0x80;
        clear_slots = WORK;
        third_slot->sprites[2].commands = (const SpriteCommand *)D_8019A464;
        clear_slots->sprites[3].flags = 0;
        WORK->sprites[4].flags = 0;
        WORK->sprites[5].flags = 0;
        WORK->sprites[6].flags = 0;
        ((ArmyOrgWindow *)army_org_find_window(7))->field_F0 = 7;
        ((ArmyOrgWindow *)army_org_find_window(8))->field_F0 = 7;
        ((ArmyOrgWindow *)army_org_find_window(9))->field_F0 = 0xD;
        WORK->field_10A9 = 0;
        WORK->preview_open = 0;
        army_org_play_sound_effect(0x16);
        list_flags = WORK;
        list_flags->field_5E5 = 0U;
        scale_state = WORK;
        list_flags->display_flags = (u16) (list_flags->display_flags | 0x400);
        scale_state->scale = 0.1f;
        scale_state->step = 0;
        scale_state->phase++;
        return;

    case 6:
        opening = WORK;
        opening_step = opening->step;

        switch (opening_step) {
        case 0:
            opening->scale = (float) (opening->scale * 1.19f);
            if (!(opening->scale > 5.0f)) {
                return;
            }
            opening->tile = 2;
            opening_flags = WORK;
            opening->scale = 2.3f;
            opening_flags->reset_lerp = 1;
            counter_state = WORK;
            opening_flags->display_flags = 0x500U;
            counter_state->field_5E5 = (u8) (counter_state->field_5E5 + 1);
            WORK->step++;
            return;

        case 1:
            opening->scale = (float) (opening->scale * 1.09f);
            if (!(opening->scale > 8.0f)) {
                return;
            }
            opening_class = opening->selected_class;
            opening->field_10AC = 0x309;
            opening->scale = 8.0f;
            opening->preview_open = 1;
            if (opening_class == opening->current_class ||
                !(army_org_can_change_class((u8)opening->member, opening_class & 0xFF) & 0xFF)) {
                WORK->indicator_flag = 1;
            } else {
                WORK->indicator_flag = 0;
            }
            WORK->step = 0;
            WORK->phase++;
            return;

        case 2:
        default:
            return;
        }

    case 7:
        member = (u8)WORK->member;
        selection_step = WORK->step;
        previous_class = (u8)WORK->selected_class;
        animation = &WORK->sprites[2];

        switch (selection_step) {
        default: return;

        case 11:
            WORK->step++;
            return;

        case 0:
            switch ((u16)army_org_handle_class_grid_input()) {
            case 1:
                selection_message = 0;
                member = (u8)WORK->member;
                class_member = member & 0xFF;
                record = &g_player_character_records[class_member].record;
                class_result = army_org_check_member_selection(class_member, 0x1F7U, 6U);

                switch (class_result) {
                default: break;

                case -1:
                    selected_class = WORK->selected_class;
                    if (selected_class == WORK->current_class) {
                        message_or_left = 0x40038;
                        army_org_show_message_at(message_or_left, 1U);
                        break;
                    }
                    if (!(army_org_can_change_class(member & 0xFF, selected_class & 0xFF) & 0xFF)) {
                        reason = WORK->class_error;
                        switch (reason) {
                        case 1:
                            message_or_left = 0x40037;
                            break;

                        case 2:
                            message_or_left = 0x4006B;
                            break;

                        case 3:
                            message_or_left = 0x40005;
                            break;

                        case 4:
                            message_or_left = 0x4003B;
                            break;

                        case 5:
                            message_or_left = 0x4007B;
                            break;

                        default:
                            message_or_left = 0x40039;
                            break;
                        }
                        army_org_show_message_at(message_or_left, 1U);
                        break;
                    }
                    primary_class = record->primary_class_id;
                    mapped_class = D_801EF3B8[primary_class];
                    related_class = record->secondary_class_id;
                    if (mapped_class != 0 && g_class_records[primary_class].related_class_id == related_class) {
                        related_class = mapped_class;
                    }
                    requested_class = WORK->selected_class;
                    if (((requested_class == 0x26) | (requested_class == 0x2B)) ||
                        requested_class == 0x2C) {
                        WORK->step++;
                        army_org_show_message_at(0x4006C, 1U);
                        break;
                    }
                    selected_member = member & 0xFF;
                    if (!(army_org_can_change_class(selected_member, (s32) related_class) & 0xFF)) {
                        WORK->step++;
                        army_org_show_message_at(0x4006C, 1);
                        break;
                    }
                    equipment_cost = army_org_calc_class_change_equipment_cost(selected_member,
                        (u8)WORK->selected_class);
                    if (equipment_cost != 0) {
                        D_801939DC = equipment_cost;
                        WORK->step = 2;
                        army_org_show_message_at(0x4003C, 1);
                    } else {
                        WORK->step = 3;
                    }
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
                        selection_message = 0x37;
                        break;
                    }
                    /* fall through */

                case 3:
                    army_org_play_sound_effect(7);
                    army_org_load_class_sprite((s32) record->primary_class_id, 0);
                    army_org_show_message_at((record->primary_class_id - 0x51) | 0x1E0000, 1U);
                    break;

                case 6:
                case 7:
                    selection_message = 0x37;
                    break;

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

            case 2:
                army_org_play_sound_effect(0x17);
                WORK->phase++;
                return;

            case 3:
                WORK->field_60D = 1;
                WORK->field_98 = 0U;
                func_000c4a40(WORK->point_list, 8);
                menu_id = 0xD;
                menu_mode = 1;
                army_org_push_menu_state(menu_id, menu_mode, 0U);
                return;

            default:
                if (previous_class == (u8)WORK->selected_class) {
                    return;
                }
                army_org_play_sound_effect(0x2E2);
                army_org_build_class_requirement_chart((u8)WORK->selected_class);
                army_org_count_class_change_availability();
                current_class = WORK->selected_class;
                if (current_class == WORK->current_class) {
                    WORK->indicator_flag = 1;
                    return;
                }
                if (!(army_org_can_change_class(member & 0xFF, current_class & 0xFF) & 0xFF)) {
                    WORK->indicator_flag = 1;
                    return;
                }
                WORK->indicator_flag = 0;
                return;
            }

        case 1:
            confirmation = WORK;
            if (confirmation->dialog_result == 0) {
                pending_cost = army_org_calc_class_change_equipment_cost(
                    (u8)confirmation->member, (u8)confirmation->selected_class);
                if (pending_cost != 0) {
                    s16 *step;

                    D_801939DC = pending_cost;
                    /* Keep the cost store ahead of the step load in KMC. */
                    step = &WORK->step;
                    (*step)++;
                    army_org_show_message_at(0x4003C, 1U);
                    return;
                }
                WORK->step = 3;
                WORK->flags_A0 = (u8) (WORK->flags_A0 | 0x80);
                return;
            } else {
                confirmation->step = 0;
                menu_id = 0xA;
                menu_mode = 0;
                army_org_push_menu_state(menu_id, menu_mode, 0U);
                return;
            }

        case 2:
            if (WORK->dialog_result == 0) {
                WORK->step++;
                WORK->flags_A0 = (u8) (WORK->flags_A0 | 0x80);
                army_org_push_menu_state(0xAU, 0U, 0U);
                return;
            }
            WORK->step = 0;
            menu_id = 0xA;
            menu_mode = 0;
            army_org_push_menu_state(menu_id, menu_mode, 0U);
            return;

        case 3:
            WORK->field_10A9 = 0;
            change_flags = WORK;
            change_flags->flags_A0 = (u8) (change_flags->flags_A0 | 0x80);
            cost_work = WORK;
            change_flags->preview_open = 0;
            cost = army_org_calc_class_change_equipment_cost(member & 0xFF, (u8)cost_work->selected_class);
            if (cost != 0) {
                s32 *goth = &g_player_goth;
                *goth -= cost;
            }
            army_org_play_sound_effect(0x277);
            change_state = WORK;
            change_state->sprites[2].flags = 0x80;
            motion_state = WORK;
            change_state->sprites[2].commands = (const SpriteCommand *)D_8019A46C;
            army_org_init_class_change_motion(&motion_state->motion[0], 45.0f, 175.0f);
            army_org_init_class_change_motion(&WORK->motion[1], 38.0f, 125.0f);
            army_org_init_class_change_motion(&WORK->motion[2], 41.0f, 125.0f);
            army_org_init_class_change_motion(&WORK->motion[3], 40.0f, 135.0f);
            motion_state = WORK;
            motion_state->timer = 4U;
            motion_state->step++;
            return;

        case 4:
            if (WORK->timer != 0) {
                return;
            }
            func_0003fb94(&D_800EB240, 0x275);
            WORK->step++;
            return;

        case 5:
            index = 3;
            if (animation->repeat == 0) {
                return;
            }
            sequence = (const SpriteCommand *)D_8019A528;
            row_state = WORK;
            row_state->timer = 0x14U;
            row_state->show_member_sprite = 0;
            do {
                first_row = WORK;
                first_row->sprites[index].commands = sequence;
                first_row->sprites[index].flags = 0x80;
                index++;
            } while (index < 7);
            WORK->step++;
            return;

        case 6:
            if (WORK->timer != 0) {
                return;
            }
            WORK->timer = 0xFU;
            WORK->step++;
            return;

        case 7:
            window = (ArmyOrgWindow *)army_org_find_window(0xB);
            timer_state = WORK;
            timer = timer_state->timer;
            if (timer != 0) {
                message_or_left = window->current[0];
                if (timer & 1) {
                    message_or_left += 2;
                } else {
                    message_or_left -= 2;
                }
                shift_work = WORK;
                /* The one-iteration scope keeps the window pointer live in KMC.
                 * Read the timer before the volatile right edge to preserve load order. */
                do {
                    window->current[0] = message_or_left;
                } while (0);
                second_timer = shift_work->timer;
                right = ((volatile ArmyOrgWindow *)window)->current[2];
                ((volatile ArmyOrgWindow *)window)->current[2] = right + (second_timer & 1 ? 2 : -2);
                return;
            }
            timer_state->sprites[3].flags = 0;
            WORK->sprites[4].flags = 0;
            WORK->sprites[5].flags = 0;
            WORK->sprites[6].flags = 0;
            first_reset = WORK;
            first_reset->sprites[0].flags = 0x80;
            second_reset = WORK;
            first_reset->sprites[0].commands = (const SpriteCommand *)D_8019A4C4;
            second_reset->sprites[1].flags = 0x80;
            third_reset = WORK;
            second_reset->sprites[1].commands = (const SpriteCommand *)D_8019A4D0;
            third_reset->sprites[2].flags = 0x80;
            row_state = WORK;
            third_reset->sprites[2].commands = (const SpriteCommand *)&D_8019A4DC;
            row_state->step++;
            return;

        case 8:
            index = 3;
            if (animation->repeat == 0) {
                return;
            }
            do {
                second_row = WORK;
                second_row->sprites[index].commands = (const SpriteCommand *)D_8019A538;
                second_row->sprites[index].flags = 0x80;
                index++;
            } while (index < 7);
            army_org_init_class_change_motion(&WORK->motion[0], 100.0f, 125.0f);
            army_org_init_class_change_motion(&WORK->motion[1], 81.0f, 100.0f);
            army_org_init_class_change_motion(&WORK->motion[2], 108.0f, 93.0f);
            army_org_init_class_change_motion(&WORK->motion[3], 78.0f, 100.0f);
            next_step = WORK;
            next_step->timer = 3U;
            next_step->step++;
            return;

        case 9:
            if (WORK->timer == 1) {
                func_0003fb94(&D_800EB290, 0x276);
            }
            index = 0;
            if (animation->repeat != 2) {
                return;
            }
            member = (u8)WORK->member;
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
            if (related_class != 0) {
                next_class = WORK->selected_class;
                if (next_class == D_801EF3B8[old_class]) {
                    character->secondary_class_id = related_class;
                } else {
                    character->secondary_class_id = (u8) next_class;
                }
            } else {
                character->primary_class_id = (u8) WORK->selected_class;
                character->secondary_class_id = (u8) WORK->selected_class;
            }
            for (index = 0; index < 4; index++) {
                equipment_class = (u8)WORK->selected_class;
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
            if (ARMY_ORG_WORKSPACE->members[member_index].flags & 8) {
                assigned_squad = army_org_find_member_squad(member_index) & 0xFF;
                army_org_update_squad_item_capacity(assigned_squad);
                previous_movement = army_org_get_squad_movement_type(assigned_squad);
                assigned = &ARMY_ORG_WORKSPACE->squads[assigned_squad];
                movement = army_org_get_squad_movement_type(assigned_squad);
                assigned->field_1D = movement;
                if (previous_movement != (u8)movement && (assigned->flags & 8)) {
                    owner_legion = army_org_find_squad_legion(assigned_squad) & 0xFF;
                    ARMY_ORG_WORKSPACE->legions[owner_legion].field_0A = func_000bd26c(owner_legion);
                }
            }
            army_org_build_class_equipment_indices();
            army_org_count_class_change_availability();
            new_sequence = WORK;
            new_sequence->sprites[2].flags = 0x80;
            next_step = WORK;
            new_sequence->sprites[2].commands = (const SpriteCommand *)D_8019A498;
            next_step->step++;
            return;

        case 10:
            army_org_prepare_member_sprite_preview(WORK->member);
            WORK->show_member_sprite = 1;
            WORK->step++;
            return;

        case 12:
            index = 0;
            if (animation->repeat == 0) {
                return;
            }
            do {
                WORK->sprites[index + 3].flags = 0;
                WORK->sprites[index + 3].frame = 0;
                index++;
            } while (index < 4);
            index = 0;
            WORK->current_class = (u8) WORK->selected_class;
            do {
                equipped = army_org_get_character_equipment(0, member & 0xFF, (u8)(index + 1));
                equipment_offset = index * sizeof(equipped);
                index++;
                ((ClassEquipmentSlot *)(g_army_org_workspace + equipment_offset))->id = equipped;
            } while (index < 4);
            new_class = WORK->selected_class;
            if (((new_class == 0x26) | (new_class == 0x2B)) || new_class == 0x2C) {
                army_org_mark_class_change_candidates();
                WORK->phase++;
                army_org_play_sound_effect(0x17);
            }
            army_org_build_class_change_list();
            class_list = WORK;
            class_list->indicator_flag = 1;
            refresh_state = WORK;
            class_list->field_10AC = 0x309;
            class_list->preview_open = 1;
            updated_member = member & 0xFF;
            refresh_state->step = 0;
            if (((ArmyOrgWorkspace *)refresh_state)->members[updated_member].flags & 8) {
                squad_index = (u8)army_org_find_member_squad(updated_member);
                squad = squad_index & 0xFFFF;
                if (squad != 0xFF) {
                    army_org_refresh_squad(squad);
                    if (ARMY_ORG_WORKSPACE->squads[squad].flags & 8) {
                        index = army_org_find_squad_legion(squad_index) & 0xFF;
                        if (index != 0xFF) {
                            legion = &ARMY_ORG_WORKSPACE->legions[index];
                            legion->field_0A = func_000bd26c(index);
                            legion->field_0B = army_org_calc_legion_field_0b(index);
                        }
                    }
                }
            }
            WORK->flags_A0 = (u8) (WORK->flags_A0 & 0x7F);
            return;
        }

    case 8:
        army_org_close_window_by_id(8);
        army_org_close_window_by_id(7);
        army_org_close_window_by_id(9);
        army_org_close_window_by_id(0xA);
        army_org_close_window_by_id(0xB);
        army_org_ensure_action_window();
        WORK->field_5E5 = 1U;
        WORK->step = 0;
        if (WORK->menu_selection == 0) {
            WORK->action = 0x1F;
            WORK->phase = 8;
            return;
        }
        army_org_update_selection_list_flags(0U, 0x1F7, 6);
        WORK->phase++;
        return;

    case 9:
        closing = WORK;
        closing_step = closing->step;
        switch (closing_step) {
        case 0:
            closing->scale *= 0.95f;
            if (!(closing->scale < 2.0f)) {
                return;
            }
            closing->tile = 1;
            closing_list = WORK;
            closing_list->display_flags = 0x40EU;
            closing_list->field_10AC = 0x309;
            closing_list->preview_open = 1;
            closing_list->field_10A9 = 8;
            army_org_get_selection_panel_bounds(&end_left, &end_top, &end_right, &end_bottom);
            closing_window = army_org_find_window(0);
            window = (ArmyOrgWindow *)closing_window;
            army_org_start_window_open(closing_window, (s16)window->current[0], (s16)window->current[1],
                (s16)window->current[2], (s16)window->current[3], end_left, end_top, end_right, end_bottom);
            army_org_set_window_start_bounds(closing_window, (s32) end_left, (s32) end_top, (s32) end_right, (s32) end_bottom);
            WORK->step++;
            return;

        case 1:
            closing->scale = (float) (closing->scale * 1.19f);
            if (!(closing->scale > 14.0f)) {
                return;
            }
            closing->field_609 = 0;
            restore_list = WORK;
            closing->display_flags = (u16) (closing->display_flags & 0xFBFF);
            restore_list->phase = 2;
            restore_list->field_10AC = 0x309;
            restore_list->preview_open = 1;
            return;

        default:
            return;
        }

    case 99:
        WORK->display_flags = (u16) (WORK->display_flags & 0xFBFF);
        resource_free(WORK->vertices);
        resource_free(WORK->requirements);
        resource_free(WORK->class_assets);
        army_org_reset_menu_after_action();
        return;

    default:
        return;
    }
}
