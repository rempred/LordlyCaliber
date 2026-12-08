#include "common/bcopy.h"
#include "game/battle_recruitment.h"
#include "game/battle_roster_side_one.h"
#include "game/battle_roster_types.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

extern void bzero(void *destination, s32 size);
extern u8 func_8016C048(void);
extern void func_8016C0C8(u8 index);
extern s32 inventory_find_equipment_index(s32 equipment_id);

enum {
    EQUIPMENT_SLOT_COUNT = 4,
    INVENTORY_CAPACITY = 0x116,
    INVENTORY_COUNT_LIMIT = 99
};

static inline s32 find_empty_player_character_slot(void)
{
    s32 index;

    for (index = 1; index < CHARACTER_TABLE_CAPACITY; index++) {
        if (g_player_character_records[index].record.primary_class_id == 0) {
            return index;
        }
    }
    return 0;
}

/* Copy the first side-one actor's scenario member into the player army. */
void battle_recruit_side_one_member(void)
{
    BattleRosterRecord *actor = (BattleRosterRecord *)battle_roster_find_first_side_one();
    CharacterRecord56 *destination;
    InventoryEntry *inventory;
    u16 equipment[EQUIPMENT_SLOT_COUNT];
    u16 *equipment_slots;
    u32 slot;
    s32 destination_index;
    u8 class_id;
    u32 default_equipment;

    destination_index = find_empty_player_character_slot();
    destination = &g_player_character_records[destination_index];
    bzero(destination, sizeof(*destination));
    bcopy(&g_scenario_character_records[actor->member_index], destination, sizeof(CharacterRecord));
    g_player_character_records[destination_index].field_34 = func_8016C048();
    func_8016C0C8((u8)destination_index);

    equipment[0] = actor->equipment_slot_0;
    equipment[1] = actor->equipment_slot_1;
    equipment[2] = actor->equipment_slot_2;
    equipment[3] = actor->equipment_slot_3;

    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_0(class_id, class_id);
    if (equipment[0] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_0 = 0;
    }
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_1(class_id, class_id);
    if (equipment[1] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_1 = 0;
    }
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_2(class_id, class_id);
    if (equipment[2] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_2 = 0;
    }
    class_id = actor->secondary_class_id.bytes.low;
    default_equipment = class_get_default_equipment_slot_3(class_id, class_id);
    /* KMC schedules the loop initializer in the final comparison's delay slot. */
    slot = 0;
    if (equipment[3] == (u16)default_equipment) {
        g_player_character_records[destination_index].record.equipment_slot_3 = 0;
    }

    equipment_slots = equipment;
    inventory = g_equipment_inventory;
    for (; (u16)slot < EQUIPMENT_SLOT_COUNT; slot++) {
        u16 equipment_id = equipment_slots[(u16)slot];
        u32 inventory_index;

        if (equipment_id == 0) {
            continue;
        }

        inventory_index = inventory_find_equipment_index(equipment_id);
        if ((u16)inventory_index < INVENTORY_CAPACITY) {
            u32 total_count = g_equipment_inventory[(u16)inventory_index].total_count;

            if (total_count < INVENTORY_COUNT_LIMIT) {
                u32 updated_total = total_count + 1;

                inventory[(u16)inventory_index].total_count = updated_total;
            }
            inventory[(u16)inventory_index].equipped_count =
                g_equipment_inventory[(u16)inventory_index].equipped_count + 1;
        } else {
            for (inventory_index = 0; (u16)inventory_index < INVENTORY_CAPACITY; inventory_index++) {
                if (g_equipment_inventory[(u16)inventory_index].equipment_id == 0) {
                    u16 added_equipment = equipment_slots[(u16)slot];

                    g_equipment_inventory[(u16)inventory_index].total_count = 1;
                    g_equipment_inventory[(u16)inventory_index].equipped_count = 1;
                    g_equipment_inventory[(u16)inventory_index].equipment_id = added_equipment;
                    break;
                }
            }
        }
    }
}
