#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_sale_quantity.h"
#include "game/army_org_window_calls.h"
#include "game/character_equipment_preview.h"
#include "game/menu_cursor_stack.h"

#define WORK g_army_org_workspace
#define FIELD(type, base, offset) (*(type *)((u8 *)(base) + (offset)))
#define PHASE(base) FIELD(s16, base, 0x122)
#define STEP(base) FIELD(s16, base, 0x124)
#define SCALE(base) FIELD(float, base, 0x24F8)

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
    u8 *next_menu;
    u8 *cancel_menu;
    u8 *closing_menu;
    u8 *list_menu;
    Spin5FC *quantity;
    u8 *menu;
    u8 *class_list;
    u8 *list_start;
    u8 *list_display;
    u8 *confirm_menu;
    u8 *exiting_menu;
    u8 *purchase_menu;
    u8 *closing_display;

    menu = WORK;
    phase = PHASE(menu);
    quantity = (Spin5FC *)(menu + 0x174);
    switch (phase) {
    case 0:
        menu[0x98] = 0;
        quantity->min = 1;
        quantity->pos = 1;
        quantity->speed = 0;
        FIELD(void *, WORK, 0x64) = resource_load_decompressed(0x01DCBFC2);
        FIELD(void *, WORK, 0x80) = resource_load_decompressed(0x01E39C4E);
        army_org_release_window(army_org_find_window(17));
        army_org_open_animated_window(14, 10, army_org_draw_class_set_price_and_counts, 16, 12, 32, 28, 40, 38, 232, 92);
        army_org_open_animated_window(12, 10, (ArmyOrgWindowCallback)army_org_draw_selected_class_heading,
                      16, 12, 32, 28, 24, 20, 248, 42);
        army_org_open_animated_window(13, 10, army_org_draw_class_set_stock, 16, 12, 32, 28, 126, 20, 296, 92);
        army_org_find_window(13)[0xF0] = 10;
        army_org_open_animated_window(10, 10, (ArmyOrgWindowCallback)army_org_draw_window_goth_balance,
                      312, 216, 328, 232, 210, 204, 296, 224);
        list_start = WORK;
        FIELD(s16, list_start, 0x5EA) = 0;
        FIELD(u16, list_start, 0x5E8) = 2U;
        army_org_build_purchasable_class_list();
        class_list = WORK;
        first_class = FIELD(u16, class_list, 0x1C0E) & 0x7F;
        FIELD(u16, class_list, 0x5E8) = first_class;
        quantity->max = army_org_get_class_equipment_set_purchase_limit((u8)first_class);
        army_org_build_class_equipment_indices();
        army_org_build_purchasable_class_list();
        army_org_play_sound_effect(0x16);
        list_display = WORK;
        list_display[0x5E5] = 0;
        next_menu = WORK;
        FIELD(u16, list_display, 0x130) |= 0x400;
        next_phase = (u16)PHASE(next_menu);
        SCALE(next_menu) = 0.1f;
        STEP(next_menu) = 0;
        goto advance_phase;

    case 1:
        opening_step = STEP(menu);
        switch (opening_step) {
        case 0:
            SCALE(menu) *= 1.19f;
            if (!(SCALE(menu) > 5.0f)) {
                return;
            }
            {
                u8 *view, *active, *transition;
                menu[0x88] = 2;
                view = WORK;
                SCALE(menu) = 2.0f;
                view[0x60A] = 1;
                active = WORK;
                FIELD(u16, view, 0x130) = 0x600;
                active[0x5E5] = 1;
                transition = WORK;
                STEP(transition)++;
            }
            return;

        case 1:
            SCALE(menu) *= 1.09f;
            if (!(SCALE(menu) > 11.0f)) {
                return;
            }
            SCALE(menu) = 11.0f;
            STEP(menu)++;
            return;

        case 2:
            PHASE(menu) = (s16)(phase + 1);
        }
        return;

    case 2:
        army_org_build_class_equipment_indices();
        army_org_build_purchasable_class_list();
        list_menu = WORK;
        FIELD(s32, list_menu, 0x10AC) = 0x309;
        FIELD(s16, list_menu, 0x10C4) = 1;
        PHASE(list_menu)++;
        if (list_menu[0x9E] == 0) {
            return;
        }
        list_menu[0x9E] = 0U;
        message = 0x5002B;
        goto show_message;

    case 3:
        previous_class = menu[0x5E9];
        action = army_org_handle_class_grid_input() & 0xFFFF;
        switch (action) {
        case 1:
            if ((u32)g_player_goth >= (u32)(army_org_get_class_equipment_set_price(WORK[0x5E9]) * quantity->pos)) {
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
            WORK[0x10A9] = 0;
            confirm_menu = WORK;
            confirm_phase = (u16)PHASE(confirm_menu);
            FIELD(s16, confirm_menu, 0x10C4) = 0;
            goto advance_confirmation;

        case 2:
            army_org_play_sound_effect(8);
            army_org_play_sound_effect(0x17);
            army_org_close_window_by_id(0xE);
            army_org_close_window_by_id(0xD);
            army_org_close_window_by_id(0xC);
            army_org_close_window_by_id(0xA);
            WORK[0x5E5] = 1;
            exiting_menu = WORK;
            STEP(exiting_menu) = 1;
            PHASE(exiting_menu) = 0x62;
            return;

        case 3:
            WORK[0x60D] = 1;
            func_000c4a40(WORK + 0x610, 7);
            army_org_push_menu_state(0xDU, 1U, 0U);
            return;

        default:
            if (FIELD(u16, WORK, 0x5E8) != previous_class) {
                army_org_play_sound_effect(0x2E2);
                quantity->max = army_org_get_class_equipment_set_purchase_limit(WORK[0x5E9]);
            }
            {
                s32 price = army_org_get_class_equipment_set_price(WORK[0x5E9]);
                requested = quantity->pos;
                if ((u32)g_player_goth < (u32)(price * requested) || quantity->max < (u32)requested) {
                    WORK[0x10A8] = 1;
                    return;
                }
            }
            WORK[0x10A8] = 0;
        }
        return;

    case 4:
        buttons = D_800E8100;
        if (!(buttons & 0x8000)) {
            goto check_cancel;
        }
        army_org_play_sound_effect(0);
        confirm_menu = WORK;
        confirm_phase = PHASE(confirm_menu);
advance_confirmation:
        PHASE(confirm_menu) = (s16)(confirm_phase + 1);
        return;
check_cancel:
        if (!(buttons & 0x4000)) {
            goto adjust_quantity;
        }
        army_org_play_sound_effect(1);
        army_org_close_window_by_id(0xF);
        cancel_menu = WORK;
        quantity->pos = 1U;
        FIELD(s32, cancel_menu, 0x10AC) = 0x309;
        FIELD(s16, cancel_menu, 0x10C4) = 1;
        PHASE(cancel_menu)--;
        return;
adjust_quantity:
        if (quantity->max == 0) {
            return;
        }
        army_org_adjust_transaction_quantity(quantity);
        return;

    case 5:
        menu[0xA0] |= 0x80;
        class_id = WORK[0x5E9];
        previous_quantity = (s32)quantity->pos;
        price_per_set = army_org_get_class_equipment_set_price(class_id);
        if (FIELD(u16, WORK, 0x12C) % 3 == 0) {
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
                        s32 offset;
                        if (index == missing) {
                            index = army_org_find_empty_equipment_inventory_slot();
                            offset = index * sizeof(*entry);
                            entry = (InventoryEntry *)(offset + (u32)inventory);
                            entry->equipment_id = item;
                            entry->equipped_count = 0;
                            entry->total_count = 0;
                        }
                        offset = index * sizeof(*entry);
                        entry = (InventoryEntry *)(offset + (u32)inventory);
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
            u8 *active;
            s32 limit;

            active = WORK;
            quantity->pos = 1;
            limit = army_org_get_class_equipment_set_purchase_limit(active[0x5E9]);
            purchase_menu = WORK;
            quantity->max = limit;
            quantity->speed = 0;
            purchase_menu[0xA0] &= 0x7F;
            next_menu = WORK;
            FIELD(u16, purchase_menu, 0x12E) = 30;
            next_phase = FIELD(u16, next_menu, 0x122);
        }
advance_phase:
        PHASE(next_menu) = (s16)(next_phase + 1);
        return;

    case 6:
        if (FIELD(u16, menu, 0x12E) != 0) {
            return;
        }
        army_org_play_sound_effect(1);
        army_org_close_window_by_id(0xF);
        PHASE(WORK) = 2;
        return;

    case 98:
        closing_step = STEP(menu);
        switch (closing_step) {
        case 1:
            SCALE(menu) *= 0.95f;
            if (!(SCALE(menu) < 2.0f)) {
                return;
            }
            menu[0x10A9] = 0;
            closing_display = WORK;
            closing_display[0x88] = 1;
            closing_menu = WORK;
            FIELD(s16, closing_display, 0x10C4) = 0;
            FIELD(u16, closing_menu, 0x130) = 0x40EU;
            STEP(closing_menu)++;
            return;

        case 2:
            SCALE(menu) *= 1.19f;
            if (!(SCALE(menu) > 12.0f)) {
                return;
            }
            {
                u16 final_phase = FIELD(u16, menu, 0x122) + 1;
                FIELD(u16, menu, 0x130) &= 0xFBFF;
                PHASE(menu) = final_phase;
            }
        }
        return;

    case 99:
        resource_free(FIELD(void *, menu, 0x80));
        resource_free(FIELD(void *, WORK, 0x64));
        army_org_reset_menu_after_action();
    }
}
