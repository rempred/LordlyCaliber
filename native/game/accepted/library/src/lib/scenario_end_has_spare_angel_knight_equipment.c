#include "game/character_equipment_preview.h"
#include "game/scenario_1b_scene.h"

/* Returns 1 if every default equipment piece for Angel Knight has at least one
 * unequipped spare copy in g_equipment_inventory, or 0 otherwise. */
s32 scenario_end_has_spare_angel_knight_equipment(void)
{
    u16 default_items[4];
    s32 slot;

    default_items[0] = class_get_default_equipment_slot_0(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);
    default_items[1] = class_get_default_equipment_slot_1(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);
    default_items[2] = class_get_default_equipment_slot_2(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);
    default_items[3] = class_get_default_equipment_slot_3(CLASS_ID_ANGEL_KNIGHT, CLASS_ID_ANGEL_KNIGHT);

    for (slot = 0; slot < 4; slot++) {
        if (default_items[slot] != 0) {
            u16 inventory_index = inventory_find_equipment_index(default_items[slot]);
            if (inventory_index >= EQUIPMENT_INVENTORY_CHECK_LIMIT ||
                !(g_equipment_inventory[inventory_index].total_count >
                  g_equipment_inventory[inventory_index].equipped_count)) {
                return 0;
            }
        }
    }
    return 1;
}
