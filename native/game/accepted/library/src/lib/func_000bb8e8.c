#include "game/character_record.h"

extern u8 *D_80196AF8;
u8 func_00043d1c(int primary, int secondary);

u8 func_000bb8e8(u16 squad)
{
    int slot = 0;
    u8 count = 0;
    u8 *row = D_80196AF8 + (0x117C + squad * 54);
    for (; slot < 9; slot++) {
        u8 member = (row + slot)[4];
        if ((member >= 100) & (member != 0xFF)) {
            member = 0;
        }
        if (member != 0xFF) {
            CharacterRecord *record = &D_80193BC0[member].record;
            if (func_00043d1c(record->primary_class_id, record->secondary_class_id) == 2) {
                count += 2;
            } else {
                count++;
            }
        }
    }
    return count;
}

