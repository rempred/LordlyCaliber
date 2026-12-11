#include "game/army_org_inventory_menu.h"
#include "game/army_org_sale_quantity.h"
#include "game/army_org_window_calls.h"
#include "game/equipment_data.h"
#include "game/menu_cursor_stack.h"

extern u32 g_player_goth[];
u16 func_000bc464(u16 category);
void func_000b4a70(s32 message);
void func_000b9234(s32 id);
u8 *func_000b8e70(s32 id);
void func_000b90e4(u8 *window, ArmyOrgWindowCallback draw, s32 left, s32 top, s32 right, s32 bottom);
void func_00098e08(s32 first, s32 window, u8 mode);
void func_0009e084(s32 first, s32 window, u8 mode);

#define WORK g_army_org_workspace
#define H(base, off) (*(u16 *)((base) + (off)))
#define PHASE(base) (*(s16 *)((base) + 0x122))

static inline s32 sellable(u16 index)
{
    if (CATEGORY(WORK) >= 7) {
        return g_item_inventory[index].field03 - g_item_inventory[index].field02;
    }
    return g_equipment_inventory[index].total_count - g_equipment_inventory[index].equipped_count;
}

static inline InventoryEntry *sale_entry(u8 *menu, u16 index)
{
    if (CATEGORY(menu) < 7) {
        return &g_equipment_inventory[index];
    }
    return (InventoryEntry *)&g_item_inventory[index];
}

void func_000cb92c(void)
{
    u8 *menu = WORK;
    Spin5FC *quantity = (Spin5FC *)(menu + 0x174);
    ArmyOrgListCursor *cursor = (ArmyOrgListCursor *)(menu + 0x1BDA);
    s16 phase = PHASE(menu);
    u8 *window;
    u8 category, previous_row;
    u16 index, action, previous_quantity;
    InventoryEntry *entry;
    u32 price;

    switch (phase) {
    case 0:
        menu[0x1DFE] = 3;
        WORK[0x9A] = 1;
        WORK[0x9C] = 1;
        quantity->min = 1;
        quantity->pos = 1;
        quantity->speed = 0;
        index = ROW_INDEX(WORK, SELECTION(WORK));
        {
            s16 maximum = sellable(index);
            /* KMC barrier: store the bound before setting up the window lookup. */
            do {
                ((Spin5FC *)(menu + 0x174))->max = maximum;
            } while (0);
        }
        {
            ArmyOrgWindow *bounds;
            s16 left;
            window = func_000b8e70(5);
            bounds = (ArmyOrgWindow *)window;
            left = bounds->current[0];
            func_000b90e4(window, func_00098e08, left, (s16)(bounds->current[1] + 4),
                          (s16)(bounds->current[0] + 156), (s16)(bounds->current[3] - 8));
        }
        func_000b93d4(6, 10, func_0009e084, 292, 214, 296, 222, 210, 202, 296, 222);
        WORK[0x1E2C] = 4;
        MENU_PHASE++;
        func_000ae30c(10, 0, 0);
        break;
    case 1:
        previous_row = ROW_INDEX(menu, cursor->position);
        category = menu[0x9D];
        if (D_800E8700 & 0x200) {
            func_000cc2ac(-1);
        } else if (D_800E8700 & 0x100) {
            func_000cc2ac(1);
        } else {
            action = func_000c8d28(&cursor->position);
            switch (action) {
            case 1:
                index = ROW_INDEX(WORK, cursor->position);
                if (CATEGORY(WORK) >= 7 ? g_item_inventory[index].field03 == g_item_inventory[index].field02 : g_equipment_inventory[index].total_count == g_equipment_inventory[index].equipped_count) {
                    func_000b4a70(0x40014);
                } else {
                    army_org_play_sound_effect(6);
                    H((u8 *)cursor, 8) = cursor->position;
                    window = func_000b8e70(0x400);
                    window[0xE6] &= ~4;
                    WORK[0x9A] = 2;
                    quantity->speed = 0;
                    MENU_PHASE++;
                }
                break;
            case 2:
                army_org_play_sound_effect(8);
                WORK[0x1DFE] = 3;
                MENU_PHASE = 99;
                break;
            default:
                func_000c8f04(&cursor->position);
                break;
            }
            index = ROW_INDEX(WORK, cursor->position);
            quantity->max = sellable(index);
        }
        index = ROW_INDEX(WORK, cursor->position);
        if (index != previous_row || WORK[0x9D] != category) {
            show_inventory_entry(index);
        }
        break;
    case 2:
        if (D_800E8100 & 0x8000) {
            PHASE(menu)++;
            H(menu, 0x124) = 0;
            menu[0xA0] |= 0x80;
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            window = func_000b8e70(0x400);
            window[0xE6] |= 4;
            WORK[0x9A] = 1;
            quantity->pos = 1;
            MENU_PHASE--;
        } else {
            func_000c905c(quantity);
        }
        break;
    case 3:
        index = ROW_INDEX(menu, cursor->position);
        entry = sale_entry(menu, index);
        previous_quantity = quantity->pos;
        if (CATEGORY(WORK) < 7) {
            price = g_equipment_table[entry->equipment_id].price >> 2;
        } else {
            price = ITEM_TABLE[entry->equipment_id].price >> 2;
        }
        if ((u16)(H(WORK, 0x12C) % 3) == 0) {
            s32 step;
            u32 goth, credited;
            step = quantity->pos >= 11 ? 10 : 1;
            entry->total_count -= step;
            quantity->pos -= step;
            credited = g_player_goth[0] + price * step;
            goth = credited > 9999999U ? 9999999U : credited;
            g_player_goth[0] = goth;
        }
        if (!(*(s16 *)(WORK + 0x124)) || previous_quantity != quantity->pos) {
            H(WORK, 0x124) = 1;
            army_org_play_sound_effect(18);
        }
        if (!quantity->pos) {
            if (!entry->total_count) {
                u16 last_index;
                u8 remaining;
                ARMY_ORG_WORKSPACE->field_1DED = func_000bc464(CATEGORY(WORK) - 1);
                remaining = ARMY_ORG_WORKSPACE->field_1DED;
                if (remaining == 0) {
                    u8 *category_state;
                    CATEGORY(WORK) = 0;
                    do {
                        WORK[0x9D] = (WORK[0x9D] + 1) % WORK[0x1DFF];
                        category_state = WORK + WORK[0x9D];
                    } while (!category_state[0x1E00]);
                    category_state[0x1DF6] = cursor->position;
                    (WORK + WORK[0x9D])[0x1DEE] = cursor->first_visible;
                    ARMY_ORG_WORKSPACE->field_1DED = func_000bc464(CATEGORY(WORK) - 1);
                    cursor->last_index = ARMY_ORG_WORKSPACE->field_1DED - 1;
                    WORK[0x1DFF]--;
                } else {
                    u16 first_visible;
                    s32 page_start;
                    last_index = ARMY_ORG_WORKSPACE->field_1DED - 1;
                    first_visible = cursor->first_visible;
                    cursor->last_index = last_index;
                    page_start = first_visible & 0xFFFF;
                    if (page_start + cursor->visible_count - 1 > (last_index & 0xFFFF)) {
                        u16 adjusted;
                        if (page_start == 0) {
                            adjusted = 0;
                        } else {
                            adjusted = first_visible - 1;
                        }
                        cursor->first_visible = adjusted;
                    }
                }
                if (cursor->position > cursor->last_index) {
                    cursor->position = cursor->last_index;
                }
            }
            index = ROW_INDEX(WORK, cursor->position);
            show_inventory_entry(index);
            entry = sale_entry(WORK, index);
            {
                s32 remaining = entry->total_count - entry->equipped_count;
                quantity->pos = 1;
                quantity->max = remaining;
            }
            WORK[0xA0] &= ~0x80;
            window = func_000b8e70(0x400);
            window[0xE6] |= 4;
            WORK[0x9A] = 1;
            MENU_PHASE = 1;
        }
        break;
    case 99:
        if (func_000b8e70(6)) {
            func_000b9234(6);
            window = func_000b8e70(5);
            func_000b90e4(window, func_00090E54, (s16)((ArmyOrgWindow *)window)->current[0], 182, 296, 222);
            func_000ae30c(10, 0, 0);
        } else {
            WORK[0x1E2C] = 0;
            func_000b4bb8();
        }
        break;
    }
}
