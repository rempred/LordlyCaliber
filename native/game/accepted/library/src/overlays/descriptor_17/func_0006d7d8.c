#include "game/ovl_17_records.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/army_records.h"

extern u8 D_80190F81;

s32 army_resolve_squad_movement_type(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);

void func_0006d7d8(MemberPlacement (*placements)[5], s32 count)
{
    u8 movement[5];
    s32 unit_index;
    u32 slot;

    for (unit_index = 0; unit_index < count; unit_index++) {
        g_squad_records[unit_index].number = unit_index + 1;
        g_squad_records[unit_index].flags = 1;
        for (slot = 0; slot < 5; slot++) {
            u8 member = placements[unit_index][slot].member;
            if (member == 0) {
                movement[slot] = 0;
            } else {
                u32 index;
                CharacterRecord *character;
                if (member >= 100) {
                    D_80190F81 -= 3;
                }
                g_squad_records[unit_index].members[slot] = placements[unit_index][slot].member;
                g_squad_records[unit_index].positions[slot] = placements[unit_index][slot].position;
                index = placements[unit_index][slot].member;
                index &= -(index < 100U);
                character = &g_player_character_records[index].record;
                movement[slot] = class_get_movement_type(character->primary_class_id, character->secondary_class_id);
            }
        }
        g_squad_records[unit_index].field_18 =
            army_resolve_squad_movement_type(movement[0], movement[1], movement[2], movement[3], movement[4]);
    }
}
