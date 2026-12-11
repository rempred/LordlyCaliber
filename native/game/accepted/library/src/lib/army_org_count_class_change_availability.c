#include "game/character_equipment_preview.h"

extern const u8 D_801EF3B8[];
s32 func_000bedb8(s32 character, s32 selected_class);
s32 inventory_find_equipment_index(s32 item);

void army_org_count_class_change_availability(void)
{
    s32 index;
    u32 eligible = 0;
    u32 available = 0;
    u32 selected = 0;
    u8 class_id;
    u8 *state;

    for (index = 1; index < CHARACTER_TABLE_CAPACITY; index++) {
        CharacterRecord *character = &g_player_character_records[index].record;
        u8 primary = character->primary_class_id;
        u8 mapped = D_801EF3B8[(u8)primary];
        u8 effective = character->secondary_class_id;

        if (mapped && g_class_records[primary].related_class_id == effective) {
            effective = mapped;
        }
        if (primary) {
            u16 current = *(u16 *)(g_army_org_workspace + 0x5E8);
            if (effective == current) {
                selected++;
                eligible++;
            } else if ((u8)func_000bedb8((u8)index, (u8)current)) {
                available++;
                eligible++;
            }
        }
    }
    class_id = g_army_org_workspace[0x5E9];
    for (index = 0; index < 4; index++) {
        u16 item = g_army_org_default_equipment_getters[index](class_id, class_id);
        if (item) {
            u8 inventory_index = inventory_find_equipment_index(item);
            u32 count = g_equipment_inventory[inventory_index].total_count
                      - g_equipment_inventory[inventory_index].equipped_count;
            if (count >= available) {
                count = available;
            }
            available = count;
        }
    }
    state = g_army_org_workspace;
    *(u16 *)(state + 0x1BF6) = selected;
    *(u16 *)(state + 0x1BF8) = selected + available;
    *(u16 *)(state + 0x1BFA) = eligible;
}
