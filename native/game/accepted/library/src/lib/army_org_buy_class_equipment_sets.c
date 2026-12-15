/*
 * Handle class equipment set purchases, from class and quantity selection
 * to adding each default item to stock and deducting the cost in Goth.
 */
#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_sale_quantity.h"
#include "game/army_org_window_calls.h"
#include "game/character_equipment_preview.h"
#include "game/menu_cursor_stack.h"

typedef struct {
    u8 pad_000[0x64];
    void *class_assets;
    u8 pad_068[0x80 - 0x68];
    void *requirements;
    u8 pad_084[4];
    u8 tile;
    u8 pad_089[0x98 - 0x89];
    u8 field_98;
    u8 pad_099[0x9E - 0x99];
    u8 message_pending;
    u8 pad_09F;
    u8 flags_A0;
    u8 pad_0A1[0x122 - 0xA1];
    s16 phase, step;
    u8 pad_126[0x12C - 0x126];
    u16 frame, timer, display_flags;
    u8 pad_132[0x174 - 0x132];
    Spin5FC quantity;
    u8 pad_17C[0x5E5 - 0x17C];
    u8 field_5E5;
    u8 pad_5E6[2];
    u16 selected_class;
    s16 class_position;
    u8 pad_5EC[0x60A - 0x5EC];
    u8 reset_lerp;
    u8 pad_60B[2];
    u8 field_60D;
    u8 pad_60E[2];
    u8 point_list[0x40];
    u8 pad_650[0x10A8 - 0x650];
    u8 indicator_flag;
    u8 field_10A9;
    u8 pad_10AA[2];
    s32 field_10AC;
    u8 pad_10B0[0x10C4 - 0x10B0];
    s16 preview_open;
    u8 pad_10C6[0x1C0E - 0x10C6];
    u16 class_list[(0x1DEC - 0x1C0E) / sizeof(u16)];
    u8 pad_1DEC[0x24F8 - 0x1DEC];
    float scale;
} ClassPurchaseMenu;

#define WORK ((ClassPurchaseMenu *)g_army_org_workspace)

typedef struct {
    u8 pad0[0xC];
    s32 x, y, w, h;
    u8 pad1C[0xE0 - 0x1C];
    s16 alpha[1];
} WinG87;

extern s32 g_player_goth;

void army_org_draw_class_set_price_and_counts(s32 unused, s32 window_address, u8 page);
void army_org_draw_selected_class_heading(s32 unused, WinG87 *window, u8 page);
void army_org_draw_window_goth_balance(void *unused, u8 *screen, s32 slot);
void army_org_draw_class_set_stock(s32 unused, s32 window_address, u8 page);
void army_org_draw_class_set_order(s32 unused, s32 window_address, u8 page);
void *resource_load_decompressed(u32 key);
void *resource_free(void *allocation);
u8 *army_org_find_window(s32 id);
void army_org_release_window(u8 *window);
void army_org_build_purchasable_class_list(void);
s32 army_org_get_class_equipment_set_price(u8 class_id);
s32 army_org_get_class_equipment_set_purchase_limit(u8 class_id);
void army_org_build_class_equipment_indices(void);
s32 army_org_handle_class_grid_input(void);
void army_org_show_message_at(s32 message, u8 mode);
void army_org_close_window_by_id(s32 id);
void func_000c4a40(void *buffer, s32 mode);
s32 army_org_find_empty_equipment_inventory_slot(void);
void army_org_reset_menu_after_action(void);

/* Adding the scaled index first preserves KMC's operand order. */
static inline InventoryEntry *inventory_entry(InventoryEntry *inventory, u16 index)
{
    s32 offset = index * sizeof(*inventory);
    return (InventoryEntry *)(offset + (u32)inventory);
}

void func_000cd3e8(void)
{
    s32 previous_quantity;
    EquipmentSelector *getter;
    s16 phase;
    s16 opening_step;
    s16 closing_step;
    s32 price_per_set;
    s32 action;
    s32 message;
    s32 slot;
    s32 amount;
    u32 first_class;
    s32 requested;
    u16 buttons;
    u16 next_phase;
    u16 confirm_phase;
    s32 class_id;
    u8 previous_class;
    ClassPurchaseMenu *next_menu;
    ClassPurchaseMenu *cancel_menu;
    ClassPurchaseMenu *closing_menu;
    ClassPurchaseMenu *list_menu;
    Spin5FC *quantity;
    ClassPurchaseMenu *menu;
    ClassPurchaseMenu *choices;
    ClassPurchaseMenu *list_start;
    ClassPurchaseMenu *list_display;
    ClassPurchaseMenu *confirm_menu;
    ClassPurchaseMenu *exiting_menu;
    ClassPurchaseMenu *purchase_menu;
    ClassPurchaseMenu *closing_display;

    menu = WORK;
    phase = menu->phase;
    quantity = &menu->quantity;
    switch (phase) {
    case 0:
        menu->field_98 = 0;
        quantity->min = 1;
        quantity->pos = 1;
        quantity->speed = 0;
        WORK->class_assets = resource_load_decompressed(0x01DCBFC2);
        WORK->requirements = resource_load_decompressed(0x01E39C4E);
        army_org_release_window(army_org_find_window(17));
        army_org_open_animated_window(14, 10, army_org_draw_class_set_price_and_counts, 16, 12, 32, 28, 40, 38, 232, 92);
        army_org_open_animated_window(12, 10, (ArmyOrgWindowCallback)army_org_draw_selected_class_heading,
                      16, 12, 32, 28, 24, 20, 248, 42);
        army_org_open_animated_window(13, 10, army_org_draw_class_set_stock, 16, 12, 32, 28, 126, 20, 296, 92);
        ((ArmyOrgWindow *)army_org_find_window(13))->field_F0 = 10;
        army_org_open_animated_window(10, 10, (ArmyOrgWindowCallback)army_org_draw_window_goth_balance,
                      312, 216, 328, 232, 210, 204, 296, 224);
        list_start = WORK;
        list_start->class_position = 0;
        list_start->selected_class = 2U;
        army_org_build_purchasable_class_list();
        choices = WORK;
        first_class = choices->class_list[0] & 0x7F;
        choices->selected_class = first_class;
        quantity->max = army_org_get_class_equipment_set_purchase_limit((u8)first_class);
        army_org_build_class_equipment_indices();
        army_org_build_purchasable_class_list();
        army_org_play_sound_effect(0x16);
        list_display = WORK;
        list_display->field_5E5 = 0;
        next_menu = WORK;
        list_display->display_flags |= 0x400;
        next_phase = (u16)next_menu->phase;
        next_menu->scale = 0.1f;
        next_menu->step = 0;
        goto advance_phase;

    case 1:
        opening_step = menu->step;
        switch (opening_step) {
        case 0:
            menu->scale *= 1.19f;
            if (!(menu->scale > 5.0f)) {
                return;
            }
            {
                ClassPurchaseMenu *view, *active, *transition;
                menu->tile = 2;
                view = WORK;
                menu->scale = 2.0f;
                view->reset_lerp = 1;
                active = WORK;
                view->display_flags = 0x600;
                active->field_5E5 = 1;
                transition = WORK;
                transition->step++;
            }
            return;

        case 1:
            menu->scale *= 1.09f;
            if (!(menu->scale > 11.0f)) {
                return;
            }
            menu->scale = 11.0f;
            menu->step++;
            return;

        case 2:
            menu->phase = (s16)(phase + 1);
        }
        return;

    case 2:
        army_org_build_class_equipment_indices();
        army_org_build_purchasable_class_list();
        list_menu = WORK;
        list_menu->field_10AC = 0x309;
        list_menu->preview_open = 1;
        list_menu->phase++;
        if (list_menu->message_pending == 0) {
            return;
        }
        list_menu->message_pending = 0U;
        message = 0x5002B;
        goto show_message;

    case 3:
        previous_class = (u8)menu->selected_class;
        action = army_org_handle_class_grid_input() & 0xFFFF;
        switch (action) {
        case 1:
            if ((u32)g_player_goth >=
                (u32)(army_org_get_class_equipment_set_price((u8)WORK->selected_class) * quantity->pos)) {
                goto check_stock;
            }
            message = 0x4004E;
            goto show_message;
check_stock:
            message = 0x4004F;
            if (quantity->pos <= (u32)quantity->max) {
                goto confirm_purchase;
            }
show_message:
            army_org_show_message_at(message, 1U);
            return;
confirm_purchase:
            army_org_play_sound_effect(6);
            army_org_open_animated_window(0xFU, 0xAU, army_org_draw_class_set_order, -8, 0xD8, 8, 0xE8, 0x18, 0xB0, 0x8A, 0xE0);
            WORK->field_10A9 = 0;
            confirm_menu = WORK;
            confirm_phase = (u16)confirm_menu->phase;
            confirm_menu->preview_open = 0;
            goto advance_confirmation;

        case 2:
            army_org_play_sound_effect(8);
            army_org_play_sound_effect(0x17);
            army_org_close_window_by_id(0xE);
            army_org_close_window_by_id(0xD);
            army_org_close_window_by_id(0xC);
            army_org_close_window_by_id(0xA);
            WORK->field_5E5 = 1;
            exiting_menu = WORK;
            exiting_menu->step = 1;
            exiting_menu->phase = 0x62;
            return;

        case 3:
            WORK->field_60D = 1;
            func_000c4a40(WORK->point_list, 7);
            army_org_push_menu_state(0xDU, 1U, 0U);
            return;

        default:
            if (WORK->selected_class != previous_class) {
                army_org_play_sound_effect(0x2E2);
                quantity->max = army_org_get_class_equipment_set_purchase_limit((u8)WORK->selected_class);
            }
            {
                s32 price = army_org_get_class_equipment_set_price((u8)WORK->selected_class);
                requested = quantity->pos;
                if ((u32)g_player_goth < (u32)(price * requested) || quantity->max < (u32)requested) {
                    WORK->indicator_flag = 1;
                    return;
                }
            }
            WORK->indicator_flag = 0;
        }
        return;

    case 4:
        buttons = D_800E8100;
        if (!(buttons & 0x8000)) {
            goto check_cancel;
        }
        army_org_play_sound_effect(0);
        confirm_menu = WORK;
        confirm_phase = confirm_menu->phase;
advance_confirmation:
        confirm_menu->phase = (s16)(confirm_phase + 1);
        return;
check_cancel:
        if (!(buttons & 0x4000)) {
            goto adjust_quantity;
        }
        army_org_play_sound_effect(1);
        army_org_close_window_by_id(0xF);
        cancel_menu = WORK;
        quantity->pos = 1U;
        cancel_menu->field_10AC = 0x309;
        cancel_menu->preview_open = 1;
        cancel_menu->phase--;
        return;
adjust_quantity:
        if (quantity->max == 0) {
            return;
        }
        army_org_adjust_transaction_quantity(quantity);
        return;

    case 5:
        menu->flags_A0 |= 0x80;
        class_id = (u8)WORK->selected_class;
        previous_quantity = (s32)quantity->pos;
        price_per_set = army_org_get_class_equipment_set_price(class_id);
        if (WORK->frame % 3 == 0) {
            amount = 1;
            if ((u16)quantity->pos < 0xBU) {
                goto update_stock;
            }
            amount = 0xA;
update_stock:
            {
                InventoryEntry *inventory;
                s32 selection, missing;

                slot = 0;
                selection = class_id;
                missing = EQUIPMENT_INVENTORY_NOT_FOUND;
                inventory = g_equipment_inventory;
                getter = g_army_org_default_equipment_getters;
                for (; slot < 4; slot++) {
                    u16 item = (*getter)(selection, selection);
                    if (item) {
                        u16 index = inventory_find_equipment_index(item);
                        InventoryEntry *entry;

                        if (index == missing) {
                            index = army_org_find_empty_equipment_inventory_slot();
                            entry = inventory_entry(inventory, index);
                            entry->equipment_id = item;
                            entry->equipped_count = 0;
                            entry->total_count = 0;
                        }
                        entry = inventory_entry(inventory, index);
                        entry->total_count += amount;
                    }
                    getter++;
                }
            }
            quantity->pos -= amount;
            {
                s32 *goth = &g_player_goth;
                *goth -= price_per_set * amount;
            }
        }
        army_org_build_class_equipment_indices();
        if (previous_quantity != quantity->pos) {
            army_org_play_sound_effect(0x12);
        }
        if (quantity->pos != 0) {
            return;
        }
        {
            ClassPurchaseMenu *active;
            s32 limit;

            active = WORK;
            quantity->pos = 1;
            limit = army_org_get_class_equipment_set_purchase_limit((u8)active->selected_class);
            purchase_menu = WORK;
            quantity->max = limit;
            quantity->speed = 0;
            purchase_menu->flags_A0 &= 0x7F;
            next_menu = WORK;
            purchase_menu->timer = 30;
            next_phase = next_menu->phase;
        }
advance_phase:
        next_menu->phase = (s16)(next_phase + 1);
        return;

    case 6:
        if (menu->timer != 0) {
            return;
        }
        army_org_play_sound_effect(1);
        army_org_close_window_by_id(0xF);
        WORK->phase = 2;
        return;

    case 98:
        closing_step = menu->step;
        switch (closing_step) {
        case 1:
            menu->scale *= 0.95f;
            if (!(menu->scale < 2.0f)) {
                return;
            }
            menu->field_10A9 = 0;
            closing_display = WORK;
            closing_display->tile = 1;
            closing_menu = WORK;
            closing_display->preview_open = 0;
            closing_menu->display_flags = 0x40EU;
            closing_menu->step++;
            return;

        case 2:
            menu->scale *= 1.19f;
            if (!(menu->scale > 12.0f)) {
                return;
            }
            {
                u16 final_phase = menu->phase + 1;
                menu->display_flags &= 0xFBFF;
                menu->phase = final_phase;
            }
        }
        return;

    case 99:
        resource_free(menu->requirements);
        resource_free(WORK->class_assets);
        army_org_reset_menu_after_action();
    }
}
