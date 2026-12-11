#include "game/scenario_item_views.h"

#define GROUP_STATE (*(u8 **)0x80196AF8)
extern s32 inventory_find_item_index(s32 item);
extern u8 class_get_item_capacity(s32 primary, s32 secondary);

static inline int member_capacity(u8 character_slot)
{
    int member, capacity;
    capacity = 0;
    for (member = 0; member < 9; member++) {
        u32 character;
        {
            u8 *row = GROUP_STATE;
            row += (u8)character_slot * 54;
            character = (row + member)[0x1180];
        }
        if (character != 0xFF) {
            u8 primary, secondary;
            if ((character == 0) | (character >= 100)) {
                primary = secondary = 1;
            } else {
                ScenarioCharacter *record = &g_player_character_records[character];
                primary = record->primary_class_id;
                secondary = record->secondary_class_id;
            }
            capacity += class_get_item_capacity(primary, secondary);
        }
    }
    return capacity;
}

void army_org_update_squad_item_capacity(s32 character_slot)
{
    int capacity, read_slot, write_slot;
    u8 *unit = GROUP_STATE + (0x117C + (u16)character_slot * 54);
    u16 *items = (u16 *)unit;
    capacity = member_capacity(character_slot);
    for (read_slot = 0, write_slot = 0; read_slot < 10; read_slot++) {
        u16 item = items[read_slot + 17];
        if (item != 0) {
            items[write_slot++ + 17] = item;
        }
    }
    for (read_slot = (u16)capacity; read_slot < 10; read_slot++) {
        u16 item = items[read_slot + 17];
        if (item != 0) {
            u16 stock = inventory_find_item_index(item);
            g_item_inventory[stock].field02--;
            {
                u8 *row = GROUP_STATE;
                row += (u16)character_slot * 54;
                *(u16 *)(row + read_slot * 2 + 0x119E) = 0;
            }
        }
    }
    {
        u8 *state = GROUP_STATE;
        int unit_offset = (u16)character_slot * 54;
        (state + unit_offset)[0x119C] = capacity;
    }
}
