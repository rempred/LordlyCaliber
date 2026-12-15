/*
 * Add the completed purchase to the owned item or equipment total.
 * Reuse the existing row or insert the ID in the first free inventory slot.
 */
#include "common/types.h"

typedef struct {
    u16 item;
    u8 field02;
    u8 field03;
} ShopEntry;

extern ShopEntry g_item_inventory[];
extern ShopEntry g_equipment_inventory[];
extern s32 inventory_find_item_index(s32 item);
extern s32 inventory_find_equipment_index(s32 item);

void func_0019B4C4(u16 item, u32 amount, u8 mode)
{
    /* Retain the word amount separately for insertion, as in B63C. */
    u32 new_slot_amount = amount;
    u16 slot;
    s32 index;
    if (item == 0) {
        return;
    }
    if (mode == 0) {
        slot = inventory_find_item_index(item);
        if (slot == 0x1FF) {
            for (index = 0; index < 40; index++) {
                if (g_item_inventory[index].item == 0) {
                    g_item_inventory[index].item = item;
                    g_item_inventory[index].field03 += new_slot_amount;
                    break;
                }
            }
        } else {
            g_item_inventory[slot].field03 += amount;
        }
    } else {
        slot = inventory_find_equipment_index(item);
        if (slot == 0x1FF) {
            for (index = 0; index < 278; index++) {
                if (g_equipment_inventory[index].item == 0) {
                    g_equipment_inventory[index].item = item;
                    g_equipment_inventory[index].field03 += new_slot_amount;
                    break;
                }
            }
        } else {
            g_equipment_inventory[slot].field03 += amount;
        }
    }
}
