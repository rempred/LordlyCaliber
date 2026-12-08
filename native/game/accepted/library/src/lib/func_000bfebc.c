#include "game/character_equipment_preview.h"

int func_000bfebc(void)
{
    int count;
    InventoryEntry *record;

    count = 0;
    record = g_equipment_inventory;
    do {
        if (record->equipment_id == 0) {
            return (u16)count;
        }
        record++;
        count++;
    } while (count < 0x116);
    return (u16)count;
}
