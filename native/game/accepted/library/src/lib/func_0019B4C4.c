#include "common/types.h"

typedef struct {
    u16 item;
    u8 field02;
    u8 field03;
} ShopEntry;

extern ShopEntry g_item_inventory[];
extern ShopEntry g_equipment_inventory[];
extern s32 func_8016B738(s32 item);
extern s32 func_8016B6FC(s32 item);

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
        slot = func_8016B738(item);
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
        slot = func_8016B6FC(item);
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
