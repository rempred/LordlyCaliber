/*
 * Browse unlocked class categories and their roster counts.
 * Save the class cursor while selecting a member and pass the chosen class
 * to the class change menu.
 */
#include "common/bcopy.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_window_calls.h"
#include "game/character_record.h"
#include "game/combat_draw.h"
#include "game/menu_cursor_stack.h"

typedef struct {
    ArmyOrgListCursor cursor;
    s16 saved_position;
} ClassList;

typedef struct {
    u8 pad_000[0x64];
    void *class_assets;
    u8 pad_068[0x80 - 0x68];
    void *requirements;
    u8 pad_084[4];
    u8 tile;
    u8 pad_089[0x97 - 0x89];
    u8 layout, field_98, detail_open;
    u8 pad_09A[3];
    u8 category_index, message_pending;
    u8 pad_09F[0x122 - 0x9F];
    s16 phase, step;
    u8 pad_126[0x130 - 0x126];
    u16 display_flags;
    u8 pad_132[2];
    ArmyOrgSelectionCursor list;
    u8 pad_154[0x18A - 0x154];
    u16 member;
    u8 pad_18C[0x5E8 - 0x18C];
    u16 selected_class;
    u8 pad_5EA[0x5F0 - 0x5EA];
    float base_x, base_y;
    u8 pad_5F8[0x609 - 0x5F8];
    u8 field_609;
    u8 pad_60A[0x610 - 0x60A];
    u8 point_list[0x40];
    u8 pad_650[0x10A9 - 0x650];
    u8 field_10A9;
    u8 pad_10AA[2];
    s32 field_10AC;
    u8 pad_10B0[0x10C4 - 0x10B0];
    s16 preview_open;
    u8 pad_10C6[0x1BD4 - 0x10C6];
    s32 action;
    u8 pad_1BD8[2];
    ClassList classes, saved_classes;
    u16 rows[255];
    u8 pad_1DEC;
    u8 row_count;
    u8 pad_1DEE[0x1DFF - 0x1DEE];
    u8 category_count;
    u8 categories[8];
    u8 pad_1E08[0x1ED0 - 0x1E08];
    CombatDrawVertex *vertices;
    u8 pad_1ED4[0x24F8 - 0x1ED4];
    float scale;
} ClassCountMenu;

#define WORK ((ClassCountMenu *)g_army_org_workspace)

extern u8 D_801939D4;
extern u8 D_801939D8;

void *resource_alloc(u32 size);
void *resource_free(void *allocation);
void *resource_load_decompressed(u32 key);
void func_000cc460(void);
void func_000BA2C0(s32 type, s32 mode);
u16 army_org_build_unlocked_class_categories(void);
u16 army_org_build_class_category_counts(u16 category);
void army_org_draw_class_count_list(s32 first, s32 window, u8 page);
void army_org_draw_selected_class_counts(s32 first, s32 window, u8 page);
void army_org_create_selection_panel(void);
void army_org_show_message_at(s32 message, u8 mode);
void army_org_set_direction_cursor(s16 x, s16 y, s8 enabled);
void army_org_close_window_by_id(s32 id);
u8 *army_org_find_window(s32 id);
void army_org_transition_window_callback(u8 *window, ArmyOrgWindowCallback draw, s32 x, s32 y, s32 w, s32 h);
s32 army_org_read_menu_direction(void);
void army_org_update_primary_selection(u8 first, u8 second);
s32 army_org_get_class_category_mask(s32 entry);
s32 army_org_get_class_change_family(s32 entry);
void func_000c4a40(void *buffer, s32 mode);
void army_org_load_class_sprite(s32 resource_index, s32 grayscale);
void army_org_get_selection_panel_bounds(s16 *x, s16 *y, s16 *w, s16 *h);
void army_org_start_window_open(u8 *window, s16 x, s16 y, s16 w, s16 h,
                   s16 target_x, s16 target_y, s16 target_w, s16 target_h);
void army_org_set_window_start_bounds(u8 *window, s32 x, s32 y, s32 w, s32 h);

static inline void show_class_message(CharacterRecord *record)
{
    army_org_play_sound_effect(7);
    army_org_load_class_sprite(record->primary_class_id, 0);
    army_org_show_message_at((record->primary_class_id - 81) | 0x1E0000, 1);
}

void func_000cc828(void)
{
    u8 *detail_flag;
    u8 previous_selection;
    s16 left, top, right, bottom;
    float closing_scale, opening_scale;
    s16 phase;
    s16 subphase;
    s32 check;
    s32 action;
    u16 message_id;
    s32 arriving = 0;
    u16 selected_entry;
    ClassList *saved_classes;
    ClassList *classes;
    u8 *window;
    ArmyOrgWindow *bounds;
    u8 member;
    u8 old_category;
    u8 category_index;
    u8 new_category;
    CharacterRecord *record;

    phase = WORK->phase;
    classes = &WORK->classes;
    saved_classes = &WORK->saved_classes;
    switch (phase) {
    case 0:
        WORK->class_assets = resource_load_decompressed(0x01DCBFC2);
        WORK->requirements = resource_load_decompressed(0x01E39C4E);
        WORK->vertices = resource_alloc(33 * sizeof(CombatDrawVertex));
        func_000cc460();
        {
            ClassCountMenu *menu = WORK;
            ClassCountMenu *display;
            menu->list.mode = 1;
            display = WORK;
            menu->list.active = 14;
            display->display_flags = 14;
        }
        func_000BA2C0(0, 2);
        WORK->category_count = army_org_build_unlocked_class_categories();
        WORK->category_index = 0U;
        WORK->row_count = army_org_build_class_category_counts(WORK->categories[WORK->category_index]);
        {
            ClassCountMenu *menu = WORK;
            u8 count = menu->row_count;
            ArmyOrgListCursor *list = &menu->classes.cursor;

            list->position = 0;
            list->visible_count = 3;
            list->first_visible = 0;
            list->last_index = count - 1;

            menu->selected_class = menu->rows[list->position];
            menu->phase++;
        }
        return;
    case 1:
        army_org_update_selection_list_flags(0U, 0x1E0, 0xA);
        {
            ClassCountMenu *menu = WORK;
            menu->base_x = 80.0f;
            menu->base_y = -60.0f;
            menu->detail_open = 1;
        }
        army_org_open_animated_window(0x400, 10, army_org_draw_class_count_list, 16, 220, 28, 228, 24, 92, 160, 224);
        army_org_create_selection_panel();
        WORK->phase++;
        army_org_show_message_at(0x50023, 1U);
        army_org_push_menu_state(10, 0, 0);
        return;
    case 2:
        WORK->field_10AC = 0x309;
        WORK->preview_open = 1;
        army_org_set_direction_cursor(0xBC, 0xCC, 1);
        WORK->field_10A9 = 9;
        WORK->detail_open = 1;
        WORK->layout = 0;
        army_org_update_selection_list_flags(0U, 0x1E0, 0xA);
        WORK->phase++;

        /* fall through */
    case 3:
        old_category = WORK->category_index;
        detail_flag = &D_801939D8;
        *detail_flag = 0;
        if (D_800E8700 & 0x200) {
            if (WORK->category_count >= 2) {
                army_org_play_sound_effect(2);
                category_index = WORK->category_index;
                if (category_index == 0) {
                    category_index = WORK->category_count;
                }
                WORK->category_index = category_index - 1;
            }
        } else if (D_800E8700 & 0x100) {
            if (WORK->category_count >= 2) {
                army_org_play_sound_effect(2);
                WORK->category_index = (WORK->category_index + 1) % (s32)WORK->category_count;
            }
        } else {
            action = army_org_handle_list_input(&classes->cursor.position);
            switch (action) {
            case 3:
                army_org_play_sound_effect(0x10);
                *detail_flag = 1;
                army_org_show_message_at(WORK->rows[classes->cursor.position] | 0x160000, 0U);
                break;
            case 2:
                army_org_play_sound_effect(1);
                army_org_close_window_by_id(0x400);
                WORK->phase = 99;
                army_org_push_menu_state(10, 0, 0);
                break;
            case 1:
                army_org_play_sound_effect(6);
                /* Save the whole list, including the position after the cursor. */
                bcopy(classes, saved_classes, sizeof(*classes));
                {
                    u16 selection = (u16)classes->cursor.position;

                    saved_classes->cursor.visible_count = 1;
                    saved_classes->cursor.first_visible = selection;
                }
                army_org_transition_window_callback(army_org_find_window(0x400), army_org_draw_selected_class_counts, 0x18, 0xA0, 0xA0, 0xE0);
                WORK->phase = 5;
                army_org_push_menu_state(0xAU, 0U, 0U);
                break;
            default:
                if (army_org_read_menu_direction() < 0) {
                    army_org_update_primary_selection(0U, 1U);
                }
                break;
            }
        }
        new_category = WORK->category_index;
        if (old_category != new_category) {
            WORK->row_count = army_org_build_class_category_counts(WORK->categories[new_category]);
            {
                s32 limit = WORK->row_count - 1;

                classes->cursor.first_visible = 0;
                classes->cursor.position = 0;
                classes->cursor.last_index = limit;
            }
        }
        selected_entry = WORK->rows[classes->cursor.position];
        previous_selection = (u8)WORK->selected_class;
        WORK->selected_class = selected_entry;
        if (selected_entry != previous_selection) {
            army_org_update_selection_list_flags(0U, 0x1E4, 0xA);
            return;
        }
        /* fall through to the unused phases */
    case 9 ... 98:
    default:
        return;
    case 4:
        arriving++;
        WORK->phase++;

        /* fall through */
    case 5:
        army_org_update_selection_list_flags(0U, 0x1F7, 9);
        army_org_set_direction_cursor(0, 0, 0);
        WORK->layout = 1;
        WORK->detail_open = 0;
        WORK->field_10A9 = 8;
        WORK->phase++;
        if (!arriving) {
            s32 reason;
            if ((u16)(army_org_get_class_category_mask((u8)WORK->selected_class) - 1) < 2) {
                reason = 39;
            } else if ((u16)army_org_get_class_change_family((u8)WORK->selected_class) == 5) {
                reason = 39;
            } else {
                reason = 40;
            }
            if (WORK->message_pending != 0) {
                WORK->message_pending = 0U;
                army_org_show_message_at(reason | 0x50000, 1);
                return;
            }
        }
        break;
    case 6:
        member = (u8)WORK->member;
        record = &g_player_character_records[member].record;
        if (D_800E8100 & 0x1000) {
            if (member == 0xFF) {
                army_org_play_sound_effect(7);
                return;
            }
            D_801939D4 = member;
            func_000c4a40(WORK->point_list, WORK->field_98 == 1);
            army_org_push_menu_state(13, 1, 0);
            return;
        }
        if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            army_org_set_direction_cursor(0xBC, 0xCC, 1);
            army_org_transition_window_callback(army_org_find_window(0x400), army_org_draw_class_count_list, 0x18, 0x5C, 0xA0, 0xE0);
            WORK->phase = 2;
            army_org_push_menu_state(0xAU, 0U, 0U);
            return;
        }
        message_id = 0;
        if (D_800E8100 & 0x8000) {
            check = army_org_check_member_selection(member, 0x1F7U, 9U);
            switch (check) {
            case -1:
                WORK->field_10A9 = 0;
                WORK->preview_open = 0;
                army_org_play_sound_effect(6);
                army_org_close_window_by_id(0x400);
                WORK->phase++;
                army_org_push_menu_state(0x3E9U, 0U, 0U);
                break;
            case 3: {
                u8 kind = record->secondary_class_id;
                if ((u32)(kind - 36) < 3 || (u32)(kind - 42) < 14) {
                    message_id = 55;
                } else {
                    show_class_message(record);
                }
                break;
            }
            case 1:
                message_id = 53;
                break;
            case 5:
                message_id = 38;
                break;
            case 6:
            case 7:
                message_id = 109;
                break;
            case 2:
                message_id = 54;
                break;
            case 8:
                army_org_play_sound_effect(7);
                break;
            case 9:
                if ((u32)(record->primary_class_id - 81) < 17) {
                    show_class_message(record);
                } else {
                    message_id = 55;
                }
                break;
            case 10:
            case 11: {
                s32 selected = WORK->selected_class;
                u32 index = (u16)selected;
                u8 alternate = g_class_records[index].related_class_id;
                message_id = 113;
                if ((u32)(selected - 36) < 3) {
                    break;
                }
                message_id = 112;
                if (index < 42) {
                    break;
                }
                if (!alternate || ((alternate != 0) & (alternate >= 42))) {
                    message_id = 113;
                }
                break;
            }
            case 12:
                message_id = 114;
                break;
            }
            if (message_id != 0) {
                army_org_show_message_at(message_id | 0x40000, 1);
                return;
            }
        } else {
            army_org_update_primary_selection(0U, 0U);
            return;
        }
        break;
    case 7:
        WORK->selected_class = WORK->rows[saved_classes->cursor.position];
        army_org_set_direction_cursor(0, 0, 0);
        WORK->action = 0x14;
        WORK->phase = 3;
        return;
    case 8: {
        ClassCountMenu *menu = WORK;

        subphase = menu->step;
        switch (subphase) {
        case 0:
            closing_scale = WORK->scale * 0.95f;
            WORK->scale = closing_scale;
            if (closing_scale < 2.0f) {
                WORK->tile = 1;
                WORK->display_flags = 0x40EU;
                WORK->field_10AC = 0x309;
                WORK->preview_open = 1;
                army_org_get_selection_panel_bounds(&left, &top, &right, &bottom);
                window = army_org_find_window(0);
                bounds = (ArmyOrgWindow *)window;
                army_org_start_window_open(window, (s16)bounds->current[0], (s16)bounds->current[1],
                    (s16)bounds->current[2], (s16)bounds->current[3], left, top, right, bottom);
                army_org_set_window_start_bounds(window, left, top, right, bottom);
                army_org_set_direction_cursor(0xBC, 0xCC, 1);
                army_org_open_animated_window(0x400, 10, army_org_draw_selected_class_counts, 16, 220, 28, 228, 24, 160, 160, 224);
                WORK->row_count = army_org_build_class_category_counts(WORK->categories[WORK->category_index]);
                classes->cursor.last_index = (s16) (WORK->row_count - 1);
                WORK->selected_class = WORK->rows[classes->cursor.position];
                army_org_update_selection_list_flags(0U, 0x1F3, 9);
                WORK->step++;
                return;
            }
            break;
        case 1:
            opening_scale = WORK->scale * 1.19f;
            WORK->scale = opening_scale;
            if (opening_scale > 14.0f) {
                ClassCountMenu *active;

                menu->field_609 = 0;
                active = WORK;
                menu->display_flags &= 0xFBFF;
                active->phase = 4;
                active->field_10AC = 0x309;
                active->preview_open = 1;
                return;
            }
            break;
        }
        break;
    }
    case 99:
        WORK->display_flags &= 0xFBFF;
        resource_free(WORK->vertices);
        resource_free(WORK->requirements);
        resource_free(WORK->class_assets);
        army_org_reset_menu_after_action();
        break;
    }
}
