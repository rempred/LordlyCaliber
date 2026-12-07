#include "game/scenario_source_record.h"
#include "game/character_equipment_preview.h"

extern InventoryEntry D_80193AC0[];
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

void func_00041674(void)
{
    u16 item = 0;
    s32 row, slot;
    u16 index;
    Func001957D0SourceRecord *unit;
    CharacterRecord *character;
    InventoryEntry *items;
    InventoryEntry *equipment;

    for (row = 39; row >= 0; row--)
        D_80193AC0[row].equipped_count = 0;
    for (row = 277; row >= 0; row--)
        D_80196B00[row].equipped_count = 0;

    row = 0;
    items = D_80193AC0;
    for (; row < 30; row++) {
        unit = &g_func_001957D0_source_records[row];
        if (unit->field_01 & 1) {
            for (slot = 0; slot < 10; slot++) {
                item = unit->field_0D[slot];
                if (item) {
                    index = find_entry(items, item, 40);
                    items[index].equipped_count = D_80193AC0[index].equipped_count + 1;
                }
            }
        }
    }
    row = 1;
    equipment = D_80196B00;
    for (; row < CHARACTER_TABLE_CAPACITY; row++) {
        character = &D_80193BC0[row].record;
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
                    equipment[index].equipped_count = D_80196B00[index].equipped_count + 1;
                }
                item = DEFAULT_SELECTORS[slot](character->primary_class_id, character->secondary_class_id);
                if (item) {
                    index = find_entry(equipment, item, 278);
                    equipment[index].equipped_count = D_80196B00[index].equipped_count + 1;
                }
            }
        }
    }
}
