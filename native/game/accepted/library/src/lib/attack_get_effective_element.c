#include "game/equipment_data.h"

u8 attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3)
{
    AttackRecord *attack;
    u16 equipment_id;
    u8 element;

    attack = &ATTACK_TABLE[(u8)attack_id];
    element = attack->element;
    if ((element != 0xFF) & (element != 0x0F)) {
        return element;
    }

    if (attack->category == 3) {
        equipment_id = equipment_find_spellbook((u16)slot0, (u16)slot1,
                                                (u16)slot2, slot3);
    } else {
        equipment_id = equipment_find_weapon((u16)slot0, (u16)slot1,
                                             (u16)slot2, slot3);
    }

    if (equipment_id == 0) {
        return 0;
    }

    return equipment_get_element(equipment_id);
}
