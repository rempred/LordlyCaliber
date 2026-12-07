#include "game/ovl_17_records.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

typedef struct {
    u8 number;
    u8 active;
    u8 members[5];
    u8 positions[5];
    u8 reserved[12];
    u8 movement;
} UnitPlacement;

extern UnitPlacement D_801971F0[];
extern u8 D_80190F81;

s32 func_00040f88(u8 first, u8 second, u8 third, u8 fourth, u8 fifth);

void func_0006d7d8(MemberPlacement (*placements)[5], s32 count)
{
    u8 movement[5];
    s32 unit_index;
    u32 slot;

    for (unit_index = 0; unit_index < count; unit_index++) {
        D_801971F0[unit_index].number = unit_index + 1;
        D_801971F0[unit_index].active = 1;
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
                D_801971F0[unit_index].members[slot] = placements[unit_index][slot].member;
                D_801971F0[unit_index].positions[slot] = placements[unit_index][slot].position;
                index = placements[unit_index][slot].member;
                index &= -(index < 100U);
                character = &D_80193BC0[index].record;
                movement[slot] = func_00043ad8(character->primary_class_id, character->secondary_class_id);
            }
        }
        D_801971F0[unit_index].movement =
            func_00040f88(movement[0], movement[1], movement[2], movement[3], movement[4]);
    }
}
