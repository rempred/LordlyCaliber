#include "common/types.h"

typedef struct FlaggedSlot {
    u16 flags;
    u8 field_02;
    u8 flags_03;
    u8 reserved_04[12];
    u32 target;
    u8 reserved_14[0x94];
} FlaggedSlot;

extern volatile u16 g_state_slot_status;
extern volatile FlaggedSlot g_state_slot_records[];
extern void func_00008380(void);
extern void func_00008388(unsigned int slot);

void func_00007688(void)
{
    int slot;
    func_00008380();
    if ((u32)g_state_slot_status != 0xFFFF) {
        for (slot = 0; slot < 6; slot++) {
            if ((g_state_slot_records[slot].flags & 0x8000) &&
                (g_state_slot_records[slot].flags_03 & 4)) {
                func_00008388(slot);
            }
        }
    }
}

static int func_00007714(unsigned int target)
{
    int slot;
    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].target == target) {
            return slot;
        }
    }
    return -1;
}
