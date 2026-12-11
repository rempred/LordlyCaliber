#include "game/character_equipment_preview.h"

/* These accesses embed retail addresses. The outer selector loop relocates its table. */
#define ITEM_VALUES ((const u16 (*)[16])0x8018C414)
#define INVENTORY_RECORDS ((InventoryEntry *)0x80196B00)
#define CLASS_EQUIPMENT_SELECTORS ((EquipmentSelector *)0x801EF288)
extern s32 inventory_find_equipment_index(s32 equipment_id);
extern void func_00023780(void *destination, u32 bytes);

static inline u32 stored_equipment(const CharacterRecord *character, u8 slot)
{
    switch (slot) {
    case 1: return character->equipment_slot_0;
    case 2: return character->equipment_slot_1;
    case 3: return character->equipment_slot_2;
    default: return character->equipment_slot_3;
    }
}

static inline u32 equipment_with_class_default(s32 slot, u32 offset, u32 base)
{
    u32 callback_slot, primary, secondary, item;
    const CharacterRecord *character;
    u8 slot_word = slot;
    character = (const CharacterRecord *)(offset + base);
    primary = character->primary_class_id;
    secondary = character->secondary_class_id;
    item = stored_equipment(character, (u8)slot_word);
    callback_slot = (u8)slot_word;
    if ((u16)item == 0 && ((callback_slot != 0) & (callback_slot < 5))) {
        item = CLASS_EQUIPMENT_SELECTORS[callback_slot - 1](primary, secondary);
    }
    return (u16)item;
}

static inline int equipment_buffer_present(const u16 *buffer, unsigned count)
{
    return buffer && count;
}

static inline void collect_equipment(s32 character_index, u16 *equipment)
{
    int slot, index;
    int written;
    character_index = (u8)character_index;

    index = 0;
    written = 0;
    do {
        u32 actual, alternative;

        slot = index + 1;
        actual = stored_equipment(&g_player_character_records[(u8)character_index].record, slot);
        equipment[written] = actual;
        alternative = equipment_with_class_default(slot, (u8)character_index * sizeof(*g_player_character_records), (u32)g_player_character_records);
        equipment[4 + written] = alternative;
        if (equipment[written] == (u16)alternative) {
            equipment[4 + written] = 0;
        }
        index++;
        written++;
    } while (index + 1 < 5);
}

s32 army_org_calc_class_change_equipment_cost(s32 character_index, s32 class_index)
{
    u16 equipment[8];
    int slot, total;

    func_00023780(equipment, 4 * sizeof(*equipment));
    character_index &= 0xFF;
    if (equipment_buffer_present(equipment + 4, 4)) {
        collect_equipment(character_index, equipment);
    }

    for (slot = 0, total = 0; slot < 4; slot++) {
        u32 item = g_army_org_default_equipment_getters[slot]((u8)class_index, (u8)class_index);
        u32 item_id = item & 0xFFFF;

        if (item_id != 0) {
            int entry;
            u32 stock = (u16)inventory_find_equipment_index(item_id);
            int available = 0;

            if (stock != 0x1FF) {
                available = INVENTORY_RECORDS[stock].equipped_count < INVENTORY_RECORDS[stock].total_count;
            }
            for (entry = 0; entry < 8; entry++) {
                if ((item & 0xFFFF) == equipment[entry]) {
                    available++;
                    break;
                }
            }
            if ((u8)available == 0) {
                total += ITEM_VALUES[(u16)item][0];
            }
        }
    }
    return total;
}
