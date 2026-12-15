#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/army_records.h"

extern SquadRecord D_801974DE[];
extern EquipmentSelector table_0024b844[];
extern void bzero(void *destination, s32 size);
#include "game/boot_memory_copy.h"
extern u8 squad_find_unused_number(void);
extern u8 character_find_unused_roster_number(void);
extern void func_00042050(u8 index);
extern void character_add_to_roster_order(u8 index);
extern s32 inventory_find_equipment_index(s32 equipment_id);

enum {
    SCENARIO_CHARACTER_LIMIT = 99,
    PLAYER_SQUAD_LIMIT = 30,
    SCENARIO_SQUAD_LIMIT = 50,
    SQUAD_MEMBER_COUNT = 5,
    SQUAD_ACTIVE_FLAG = 1,
    INVENTORY_CAPACITY = 0x116,
    INVENTORY_COUNT_LIMIT = 99,
    EQUIPMENT_SLOT_COUNT = 4,
    CLASS_SOLDIER = 1
};

/* Transfer the scenario squad containing the requested class to the player army. */
u16 scenario_transfer_squad_by_class_to_player(u16 primary_class_id)
{
    u32 player_squad_index = 0;
    u32 index = 0;
    u32 scenario_index;
    u32 source_squad_index;
    u32 slot;
    SquadRecord *scenario_squad;
    SquadRecord *squad;
    SquadRecord *destination_squad;
    u16 free_character_indices[SQUAD_MEMBER_COUNT];
    u16 *next_free_index;
    EquipmentSelector *equipment_selectors;
    InventoryEntry *inventory;
    u32 one;

    for (; index < SCENARIO_CHARACTER_LIMIT; index++) {
        if (g_scenario_character_records[index].primary_class_id == primary_class_id) {
            break;
        }
    }
    scenario_index = PLAYER_SQUAD_LIMIT;
    if (index == SCENARIO_CHARACTER_LIMIT) {
        return 0xFFFF;
    }

    scenario_squad = D_801974DE;
    for (; scenario_index < SCENARIO_SQUAD_LIMIT; scenario_index++, scenario_squad++) {
        squad = scenario_squad;

        for (slot = 0; slot < SQUAD_MEMBER_COUNT; slot++) {
            if (squad->members[slot] == index) {
                break;
            }
        }
        if (slot < SQUAD_MEMBER_COUNT) {
            break;
        }
    }
    if (scenario_index == SCENARIO_SQUAD_LIMIT) {
        return 0xFFFF;
    }
    source_squad_index = scenario_index;

    for (scenario_index = 0; scenario_index < PLAYER_SQUAD_LIMIT; scenario_index++) {
        if ((g_squad_records[scenario_index].flags & SQUAD_ACTIVE_FLAG) == 0) {
            player_squad_index = scenario_index;
            break;
        }
    }
    slot = 0;
    if (scenario_index == PLAYER_SQUAD_LIMIT) {
        return (u16)source_squad_index;
    }

    /* The retail code iterates over the five member positions here. */
    do {
        ++slot;
    } while (slot < SQUAD_MEMBER_COUNT);

    slot = 0;
    index = 0;
    {
        u32 scan_offset = 0;
        /* The retail scan advances through every empty row and stores only the first five. */
        next_free_index = free_character_indices;
        for (; index < CHARACTER_TABLE_CAPACITY; index++, scan_offset += sizeof(CharacterRecord56)) {
            if (((CharacterRecord56 *)((u8 *)g_player_character_records + scan_offset))->record.primary_class_id == 0) {
                if (slot < SQUAD_MEMBER_COUNT) {
                    *next_free_index = index;
                }
                next_free_index++;
                slot++;
            }
        }
    }

    slot = squad_find_unused_number();
    bzero(g_squad_records[source_squad_index].items, sizeof(squad->items));
    destination_squad = &g_squad_records[player_squad_index];
    memcpy_aligned(destination_squad, &g_squad_records[source_squad_index],
                   sizeof(*destination_squad));
    squad = destination_squad;
    squad->number = slot;
    func_00042050((u8)player_squad_index);

    index = 0;
    /* Class 1 skips equipment processing. A newly added stock item starts at one. */
    one = CLASS_SOLDIER;
    equipment_selectors = table_0024b844;
    inventory = g_equipment_inventory;
    for (; index < SQUAD_MEMBER_COUNT; index++) {
        SquadRecord *member_view =
            (SquadRecord *)((u8 *)squad + index);
        u16 *new_index;
        CharacterRecord56 *character;
        u16 *equipment_slot;

        if (member_view->members[0] == 0) {
            continue;
        }
        {
            u32 free_index_offset = index * sizeof(*new_index);
            new_index = (u16 *)(free_index_offset + (u32)free_character_indices);
        }
        character = &g_player_character_records[*new_index];
        bzero(character, sizeof(*character));
        slot = character_find_unused_roster_number();
        memcpy_aligned(character, &g_scenario_character_records[member_view->members[0]],
                       sizeof(CharacterRecord));
        character->field_34 = slot;
        member_view->members[0] = *new_index;
        character_add_to_roster_order((u8)*new_index);

        if (character->record.primary_class_id == one) {
            continue;
        }

        equipment_slot = &character->record.equipment_slot_0;
        slot = 0;
        do {
            u32 equipment_id;
            u32 inventory_index;
            u32 total_count;
            u32 override_id;

            equipment_id = equipment_selectors[(u16)slot](character->record.primary_class_id,
                                                          character->record.secondary_class_id);
            if ((u16)equipment_id != 0) {
                inventory_index = inventory_find_equipment_index((u16)equipment_id);
                if ((u16)inventory_index < INVENTORY_CAPACITY) {
                    total_count = g_equipment_inventory[(u16)inventory_index].total_count;
                    if (total_count < INVENTORY_COUNT_LIMIT) {
                        u32 updated_total = total_count + 1;

                        inventory[(u16)inventory_index].total_count = updated_total;
                    }
                } else {
                    for (inventory_index = 0; (u16)inventory_index < INVENTORY_CAPACITY; inventory_index++) {
                        if (g_equipment_inventory[(u16)inventory_index].equipment_id == 0) {
                            g_equipment_inventory[(u16)inventory_index].equipment_id = equipment_id;
                            g_equipment_inventory[(u16)inventory_index].total_count = one;
                            break;
                        }
                    }
                }

                if ((u16)equipment_id == *equipment_slot) {
                    *equipment_slot = 0;
                }
                override_id = *equipment_slot;
                if ((u16)override_id != 0) {
                    equipment_id = override_id;
                    inventory_index = inventory_find_equipment_index((u16)override_id);
                    if ((u16)inventory_index < INVENTORY_CAPACITY) {
                        u32 inventory_offset = (u16)inventory_index * sizeof(*inventory);
                        InventoryEntry *entry;

                        total_count = g_equipment_inventory[(u16)inventory_index].total_count;
                        if (total_count < INVENTORY_COUNT_LIMIT) {
                            /* Index-first addition preserves retail's ADDU operand order. */
                            entry = (InventoryEntry *)(inventory_offset + (u32)inventory);
                            total_count++;
                            entry->total_count = total_count;
                        }
                    } else {
                        for (inventory_index = 0; (u16)inventory_index < INVENTORY_CAPACITY; inventory_index++) {
                            if (g_equipment_inventory[(u16)inventory_index].equipment_id == 0) {
                                g_equipment_inventory[(u16)inventory_index].equipment_id = equipment_id;
                                g_equipment_inventory[(u16)inventory_index].total_count = one;
                                break;
                            }
                        }
                    }
                }
            }
            slot++;
            equipment_slot++;
        } while ((u16)slot < EQUIPMENT_SLOT_COUNT);
    }
    return 0;
}
