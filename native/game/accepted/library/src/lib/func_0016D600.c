#include "game/scenario_loader_165fc0.h"
#include "common/types.h"
#include "game/ovl04_window_records.h"

extern u8 D_8021EF04, D_8021EF06;
int func_0000735C(u16, void *, s16, s16, u16, u16, u16);

void func_0016D600(void *value, u8 selection)
{
    int slot;
    D_8021EF04 = 1;
    D_8021EF06 = selection;
    slot = func_0000735C(0xC000, func_0016D6A4, 10, 10, 20, 20, 200);
    g_state_slot_records[slot].unk88 = selection;
    g_state_slot_records[slot].slotsB[0] = value;
}
