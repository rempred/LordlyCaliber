#include "game/character_equipment_preview.h"
#include "game/equipment_data.h"

extern s32 g_player_goth;

s32 func_000bf788(u8 class_id)
{
    s32 slot;
    s32 limit;
    u32 price;
    s32 affordable;
    InventoryEntry *stock;
    s32 class_word;

    slot = 0;
    limit = EQUIPMENT_INVENTORY_MAX_STACK;
    price = 0;
    class_word = class_id;
    stock = g_equipment_inventory;

    for (; slot < 4; slot++) {
        u16 equipment = g_army_org_default_equipment_getters[slot](class_word, class_word);
        if (equipment != 0) {
            s32 room;
            price += g_equipment_table[equipment].price;
            room = EQUIPMENT_INVENTORY_MAX_STACK -
                stock[(u16)inventory_find_equipment_index(equipment)].total_count;
            if (room < limit) {
                limit = room;
            }
        }
    }
    affordable = (u32)g_player_goth / price;
    if (affordable < limit) {
        limit = affordable;
    }
    return limit;
}
