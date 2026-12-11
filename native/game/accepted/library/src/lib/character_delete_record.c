#include "game/character_equipment_preview.h"

/* The four callbacks start at table_0005cec4 + 0x10. The fixed base keeps
 * KMC's indexed load inside the slot loop. */
#define DEFAULT_EQUIPMENT_SELECTORS ((EquipmentSelector *)0x80186FD4)

extern u8 g_character_roster_order[];
extern u8 equipment_get_rank(s32 equipment_id);

static inline u16 find_inventory_index(InventoryEntry *entries, u16 equipment_id)
{
    s32 index;
    InventoryEntry *entry;
    u32 id;

    index = 0;
    id = equipment_id;
    entry = entries;
    for (; index < 0x116; index++, entry++) {
        if (entry->equipment_id == id) {
            return index;
        }
    }
    return 0x1FF;
}

void character_delete_record(u8 roster, u8 member_index)
{
    CharacterRecord *character;
    u16 equipment_id = 0;
    u16 inventory_index;
    s32 slot;
    s32 next;
    InventoryEntry *inventory;

    if (roster == 0) {
        character = &g_player_character_records[member_index].record;
        slot = 0;
        inventory = g_equipment_inventory;
        for (; slot < 4; ++slot) {
            switch (slot) {
            case 0:
                equipment_id = character->equipment_slot_0;
                break;
            case 1:
                equipment_id = character->equipment_slot_1;
                break;
            case 2:
                equipment_id = character->equipment_slot_2;
                break;
            case 3:
                equipment_id = character->equipment_slot_3;
                break;
            }

            if (equipment_id != 0) {
                inventory_index = find_inventory_index(inventory, equipment_id);
                inventory[inventory_index].equipped_count =
                    g_equipment_inventory[inventory_index].equipped_count - 1;
            }

            equipment_id = DEFAULT_EQUIPMENT_SELECTORS[slot](
                character->primary_class_id, character->secondary_class_id);
            if (equipment_id != 0) {
                inventory_index = find_inventory_index(inventory, equipment_id);
                if (equipment_get_rank(equipment_id) == 0) {
                    inventory[inventory_index].total_count =
                        g_equipment_inventory[inventory_index].total_count - 1;
                }
                inventory[inventory_index].equipped_count =
                    g_equipment_inventory[inventory_index].equipped_count - 1;
                if (g_equipment_inventory[inventory_index].total_count == 0) {
                    g_equipment_inventory[inventory_index].equipment_id = 0;
                }
            }
        }

        for (slot = 1; slot < CHARACTER_TABLE_CAPACITY; slot++) {
            if (g_character_roster_order[slot] == member_index) {
                next = slot;
                while (next < CHARACTER_TABLE_CAPACITY - 1) {
                    s32 source = next + 1;
                    g_character_roster_order[next] = g_character_roster_order[source];
                    next = source;
                }
                g_character_roster_order[next] = 0xFF;
            }
        }
    } else {
        character = &g_scenario_character_records[member_index];
    }

    character->primary_class_id = 0;
    character->secondary_class_id = 0;
    character->status_flags = 0;
}
