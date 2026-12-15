/*
 * Record how many purchased items are assigned to the squad pack.
 * Find or create the item row and increment its assigned count at offset 2.
 */
#include "common/types.h"

typedef struct {
    u16 item;
    u8 field02;
    u8 field03;
} ShopEntry;

extern ShopEntry g_item_inventory[];
extern s32 inventory_find_item_index(s32 item);

void func_0019B63C(u16 item, u32 amount)
{
    /* This separate value preserves the pinned compiler's saved lifetime
     * across the lookup for the new-slot update. */
    u32 new_slot_amount = amount;
    u16 slot;
    s32 index;
    if (item == 0) {
        return;
    }
    slot = inventory_find_item_index(item);
    if (slot == 0x1FF) {
        for (index = 0; index < 40; index++) {
            if (g_item_inventory[index].item == 0) {
                g_item_inventory[index].item = item;
                g_item_inventory[index].field02 += new_slot_amount;
                break;
            }
        }
    } else {
        g_item_inventory[slot].field02 += amount;
    }
}
