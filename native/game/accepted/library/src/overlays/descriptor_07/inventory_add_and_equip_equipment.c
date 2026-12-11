#include "game/character_equipment_preview.h"

/* Adds one copy of equipment_id to g_equipment_inventory (allocating a free
 * slot if absent) and marks it equipped, clamping counts to 99. */
void inventory_add_and_equip_equipment(u16 equipment_id)
{
    s32 index;

    if (equipment_id != 0) {
        index = (u16)inventory_find_equipment_index((u16)equipment_id);
        if (index == EQUIPMENT_INVENTORY_NOT_FOUND) {
            for (index = 0; index < EQUIPMENT_INVENTORY_CAPACITY; index++) {
                if (g_equipment_inventory[index].equipment_id == 0) {
                    g_equipment_inventory[index].equipment_id = equipment_id;
                    g_equipment_inventory[index].equipped_count++;
                    g_equipment_inventory[index].total_count++;
                    break;
                }
            }
        } else {
            g_equipment_inventory[index].equipped_count++;
            g_equipment_inventory[index].total_count++;
        }
        if (g_equipment_inventory[index].total_count >= EQUIPMENT_INVENTORY_STACK_LIMIT) {
            g_equipment_inventory[index].total_count = EQUIPMENT_INVENTORY_MAX_STACK;
        }
        if (g_equipment_inventory[index].equipped_count >= EQUIPMENT_INVENTORY_STACK_LIMIT) {
            g_equipment_inventory[index].equipped_count = EQUIPMENT_INVENTORY_MAX_STACK;
        }
    }
}
