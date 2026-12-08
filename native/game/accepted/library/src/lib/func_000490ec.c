#include "game/army_records.h"

extern void func_00023780(void *destination, int size);

void func_000490ec(void)
{
    u8 *descriptor;
    SquadRecord *record;
    u8 unit_index;
    u8 member_index;
    u8 pad_index;

    descriptor = (u8 *)g_squad_records - 0x838;
    func_00023780(descriptor, 11);
    for (unit_index = 0; unit_index < 30; unit_index++) {
        for (member_index = 0; member_index < 5; member_index++) {
            if (g_squad_records[0].members[member_index] == 1) {
                break;
            }
        }
        if (member_index < 5) {
            break;
        }
    }
    record = &g_squad_records[unit_index];
    for (pad_index = 0; pad_index < 5; pad_index++) {
    }
    descriptor[0] = 1;
    descriptor[1] = 1;
    descriptor[3] = 0xFF;
    descriptor[4] = 0xFF;
    descriptor[5] = 0xFF;
    descriptor[6] = 0xFF;
    descriptor[8] = 1;
    descriptor[9] = record->field_18;
    descriptor[10] = 0xA;
}
