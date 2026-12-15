#include "game/battle_record_flag.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene_steps.h"
#include "game/character_equipment_preview.h"
#include "game/class_field_lookups.h"

typedef struct {
    u8 from;
    u8 to;
    u8 element;
    u8 str;
    u8 vit;
    u8 intl;
    u8 men;
    u8 agi;
    u8 dex;
    u8 alignLo;
    u8 alignHi;
} ClassReq213;

extern ClassReq213 D_801E5B98[16];

int battle_find_post_battle_class_change(u8 *u)
{
    BattleRosterRecord *actor = (BattleRosterRecord *)u;
    u32 i;

    if (battle_actor_is_absent_or_has_flag_0(actor)) {
        return 0;
    }
    for (i = 0; i < 16; i++) {
        u16 items[4];
        u16 slot;

        if (D_801E5B98[i].from != actor->secondary_class_id.word) {
            continue;
        }
        if (D_801E5B98[i].element != 8 && D_801E5B98[i].element != actor->element) {
            continue;
        }
        if (D_801E5B98[i].str > actor->strength || D_801E5B98[i].vit > actor->vitality ||
            D_801E5B98[i].intl > actor->intelligence || D_801E5B98[i].men > actor->mentality ||
            D_801E5B98[i].agi > actor->agility || D_801E5B98[i].dex > actor->dexterity ||
            D_801E5B98[i].alignLo > actor->alignment || D_801E5B98[i].alignHi < actor->alignment) {
            continue;
        }
        items[0] = class_get_default_equipment_slot_0(D_801E5B98[i].to, D_801E5B98[i].to);
        items[1] = class_get_default_equipment_slot_1(D_801E5B98[i].to, D_801E5B98[i].to);
        items[2] = class_get_default_equipment_slot_2(D_801E5B98[i].to, D_801E5B98[i].to);
        items[3] = class_get_default_equipment_slot_3(D_801E5B98[i].to, D_801E5B98[i].to);
        for (slot = 0; slot < 4; slot++) {
            u16 inventory_index;

            if (items[slot] == 0) {
                continue;
            }
            inventory_index = inventory_find_equipment_index(items[slot]);
            if (inventory_index >= EQUIPMENT_INVENTORY_CHECK_LIMIT) {
                return 0;
            }
            if (items[slot] == (u16)class_get_default_equipment_slot_0(
                                   actor->secondary_class_id.bytes.low, actor->secondary_class_id.bytes.low) ||
                items[slot] == (u16)class_get_default_equipment_slot_1(
                                   actor->secondary_class_id.bytes.low, actor->secondary_class_id.bytes.low) ||
                items[slot] == (u16)class_get_default_equipment_slot_2(
                                   actor->secondary_class_id.bytes.low, actor->secondary_class_id.bytes.low) ||
                items[slot] == (u16)class_get_default_equipment_slot_3(
                                   actor->secondary_class_id.bytes.low, actor->secondary_class_id.bytes.low) ||
                items[slot] == actor->equipment_slot_0 || items[slot] == actor->equipment_slot_1 ||
                items[slot] == actor->equipment_slot_2 || items[slot] == actor->equipment_slot_3) {
                continue;
            }
            if (g_equipment_inventory[inventory_index].total_count <=
                g_equipment_inventory[inventory_index].equipped_count) {
                return 0;
            }
        }
        return D_801E5B98[i].to;
    }
    return 0;
}
