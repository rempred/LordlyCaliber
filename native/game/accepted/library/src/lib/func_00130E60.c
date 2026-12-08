#include "common/types.h"

typedef struct {
    u16 item;
    u8 field02;
    u8 field03;
} EncodedItemEntry;

extern EncodedItemEntry g_equipment_inventory[];
extern EncodedItemEntry g_item_inventory[];
extern char D_801EE8C8[];
extern void func_80093540(const char *, ...);

void func_00130E60(u16 code, u8 mode)
{
    u16 item = code & 0x7FFF;
    s32 index;

    /* Explicit read/add/write avoids the pinned compiler's duplicate byte-field
     * cursors and extra reload for postfix increment. Narrowing still wraps
     * at eight bits before the following clamps. */
    if (code & 0x8000) {
        for (index = 0; index < 0x116; index++) {
            if (g_equipment_inventory[index].item == item) {
                g_equipment_inventory[index].field03 = g_equipment_inventory[index].field03 + 1;
                if (g_equipment_inventory[index].field03 >= 100) {
                    g_equipment_inventory[index].field03 = 99;
                }
                break;
            }
        }
        if (index != 0x116) {
            return;
        }
        for (index = 0; index < 0x116; index++) {
            if (g_equipment_inventory[index].item == 0) {
                g_equipment_inventory[index].item = item;
                g_equipment_inventory[index].field03 = 1;
                break;
            }
        }
        if (index == 0x116) {
            func_80093540(D_801EE8C8, item);
        }
    } else {
        for (index = 0; index < 40; index++) {
            if (g_item_inventory[index].item == item) {
                g_item_inventory[index].field03 = g_item_inventory[index].field03 + 1;
                if (mode) {
                    g_item_inventory[index].field02 = g_item_inventory[index].field02 + 1;
                }
                if (g_item_inventory[index].field03 >= 100) {
                    g_item_inventory[index].field03 = 99;
                }
                if (g_item_inventory[index].field03 < g_item_inventory[index].field02) {
                    g_item_inventory[index].field02 = g_item_inventory[index].field03;
                }
                break;
            }
        }
        if (index != 40) {
            return;
        }
        for (index = 0; index < 40; index++) {
            if (g_item_inventory[index].item == 0) {
                g_item_inventory[index].item = item;
                g_item_inventory[index].field03 = 1;
                if (mode) {
                    g_item_inventory[index].field02 = 1;
                }
                break;
            }
        }
        if (index == 40) {
            func_80093540(D_801EE8C8, item);
        }
    }
}
