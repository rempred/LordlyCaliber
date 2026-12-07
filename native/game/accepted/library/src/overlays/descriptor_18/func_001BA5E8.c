#include "common/types.h"

extern u16 D_8022A254, D_8022A218[], D_8022A830, D_8022A828, D_8022A256;
extern u16 *D_80229CB0[], *D_80229CE0[], *D_80229CEC[], *D_80229CF8[], *D_80229D04[];
extern u16 *D_80229D10[], *D_80229D28[];
extern u8 *D_800C47F0[];
extern volatile s32 D_8022A250;
extern void func_001BF4DC(void);

static __inline__ void clear_flags(u16 **slots, u16 bits) {
    s32 slot, pass;
    for (slot = 0; slot < 3; slot++) {
        u16 *flags = slots[slot];
        for (pass = 0; pass < 4; pass++) {
            *flags &= ~bits;
        }
    }
}

void func_001BA5E8(void) {
    u32 index;
    u32 mask_slot;
    u32 enable_slot;
    if (D_8022A254 & 0x8000) return;
    D_8022A254 |= 0x8000;
    for (index = 0; index < 12; index++) {
        D_8022A218[index] = *D_80229CB0[index];
    }
    func_001BF4DC();
    clear_flags(D_80229CE0, D_8022A830);
    clear_flags(D_80229CEC, D_8022A830);
    clear_flags(D_80229CF8, D_8022A830);
    clear_flags(D_80229D04, D_8022A830);
    if (D_8022A254 & 1) {
        s32 slot;
        for (slot = 0; slot < 4; slot++) {
            D_800C47F0[slot][2] = 0;
            D_800C47F0[slot][3] = 0;
        }
    }
    if (D_8022A254 & 2) {
        for (enable_slot = 0; enable_slot < 6; enable_slot++) {
            *D_80229D10[enable_slot] |= D_8022A828;
        }
        D_8022A254 &= ~2;
    }
    for (mask_slot = 0; mask_slot < 3; mask_slot++) {
        *D_80229D28[mask_slot] |= D_8022A256;
    }
    {
        void (*callback)(void) = (void (*)(void))D_8022A250;
        if (callback) callback();
    }
}
