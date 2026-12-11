#include "game/character_equipment_preview.h"

extern CharacterClassRecord D_80187BCC[];
extern int inventory_find_equipment_index(int equipment_id);

static inline void remove_equipped(u16 item)
{
    g_equipment_inventory[(u16)inventory_find_equipment_index(item)].equipped_count--;
}

static inline void change_default(u16 old_item, u16 new_item)
{
    InventoryEntry *entry;
    u16 index;
    s32 i;
    if (old_item == new_item) return;
    remove_equipped(old_item);
    index = inventory_find_equipment_index(new_item);
    if (index == 0x1FF) {
        for (i = 0; i < 0x116; ++i) {
            entry = &g_equipment_inventory[i];
            if (!entry->equipment_id) {
                index = i;
                entry->equipment_id = new_item;
                entry->total_count = 0;
                entry->equipped_count = 0;
                break;
            }
        }
    }
    entry = &g_equipment_inventory[index];
    if (entry->total_count < 99) ++entry->total_count;
    ++entry->equipped_count;
}

static inline void replace_default_equipment(CharacterRecord *character)
{
    CharacterClassRecord *old_class = &D_80187BCC[character->primary_class_id];
    CharacterClassRecord *new_class = (D_80187BCC + 1) + character->primary_class_id;
    if (character->equipment_slot_0) remove_equipped(character->equipment_slot_0);
    if (character->equipment_slot_1) remove_equipped(character->equipment_slot_1);
    if (character->equipment_slot_2) remove_equipped(character->equipment_slot_2);
    if (character->equipment_slot_3) remove_equipped(character->equipment_slot_3);
    character->equipment_slot_0 = 0;
    character->equipment_slot_1 = 0;
    character->equipment_slot_2 = 0;
    character->equipment_slot_3 = 0;
    change_default(old_class->default_equipment_slot_0, new_class->default_equipment_slot_0);
    change_default(old_class->default_equipment_slot_1, new_class->default_equipment_slot_1);
    change_default(old_class->default_equipment_slot_2, new_class->default_equipment_slot_2);
    change_default(old_class->default_equipment_slot_3, new_class->default_equipment_slot_3);
}

void character_replace_default_equipment(u8 *character_bytes)
{
    replace_default_equipment((CharacterRecord *)character_bytes);
}
