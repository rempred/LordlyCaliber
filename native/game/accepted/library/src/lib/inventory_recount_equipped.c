#include "game/army_records.h"
#include "game/character_equipment_preview.h"

extern InventoryEntry g_item_inventory[];
#define DEFAULT_SELECTORS ((EquipmentSelector *)0x80186FD4)

static inline u16 find_entry(InventoryEntry *entries, u16 equipment_id, int length)
{
    int index;
    InventoryEntry *entry;
    u32 id;
    index = 0;
    id = equipment_id;
    entry = entries;
    for (; index < length; ++index, ++entry) {
        if (entry->equipment_id == id)
            return index;
    }
    return 0x1FF;
}

void inventory_recount_equipped(void)
{
    u16 item = 0;
    s32 row, slot;
    u16 index;
    SquadRecord *unit;
    CharacterRecord *character;
    InventoryEntry *items;
    InventoryEntry *equipment;

    for (row = 39; row >= 0; row--)
        g_item_inventory[row].equipped_count = 0;
    for (row = 277; row >= 0; row--)
        g_equipment_inventory[row].equipped_count = 0;

    row = 0;
    items = g_item_inventory;
    for (; row < 30; row++) {
        unit = &g_squad_records[row];
        if (unit->flags & 1) {
            for (slot = 0; slot < 10; slot++) {
                item = unit->items[slot];
                if (item) {
                    index = find_entry(items, item, 40);
                    items[index].equipped_count = g_item_inventory[index].equipped_count + 1;
                }
            }
        }
    }
    row = 1;
    equipment = g_equipment_inventory;
    for (; row < CHARACTER_TABLE_CAPACITY; row++) {
        character = &g_player_character_records[row].record;
        if (character->primary_class_id) {
            for (slot = 0; slot < 4; slot++) {
                switch (slot) {
                case 0: item = character->equipment_slot_0; break;
                case 1: item = character->equipment_slot_1; break;
                case 2: item = character->equipment_slot_2; break;
                case 3: item = character->equipment_slot_3; break;
                }
                if (item) {
                    index = find_entry(equipment, item, 278);
                    equipment[index].equipped_count = g_equipment_inventory[index].equipped_count + 1;
                }
                item = DEFAULT_SELECTORS[slot](character->primary_class_id, character->secondary_class_id);
                if (item) {
                    index = find_entry(equipment, item, 278);
                    equipment[index].equipped_count = g_equipment_inventory[index].equipped_count + 1;
                }
            }
        }
    }
}
