#include "game/ovl14_slot_callbacks.h"
#include "game/scenario_loader_165fc0.h"
#include "common/types.h"
extern u8 *D_8021EEF4;
extern u8 D_8021EEF8;
extern u8 D_8021EEF9;
extern u8 D_8021EEFA;
extern u8 D_8021EEFB;
extern s32 D_80214F4C;

extern u8 D_800E7A32[];

extern u8 D_800E7A33;
extern s32 D_800E7A54;
extern s16 D_800E91D0;

void func_0016BA08(s32 slot)
{
    u8 *flags = D_800E7A32;
    D_800E7A44.update = func_0016BB6C;
    D_800E7A44.draw = func_0016C8B8;
    D_800E7A44.size = 0x7C;
    D_800E7A54 = 0;
    D_800E91D0 = slot;
    *flags |= 8;
    D_800E7A33 |= 1;
    *flags |= 9;
    D_8021EEF4[0x5C] = 2;
    D_8021EEF4[0x5D] = 0;
    D_8021EEF4[0x5E] = 0;
    D_8021EEF4[0x5F] = 0;
    D_8021EEF4[0x60] = 0;
    D_8021EEF4[0x61] = D_8021EEF8;
    D_8021EEF4[0x62] = D_8021EEF9;
    D_8021EEF4[0x63] = D_8021EEFA;
    D_8021EEF4[0x76] = D_8021EEFB;
    D_8021EEF4[0x77] = 0;
    D_8021EEF4[0x74] = 0;
    D_8021EEF4[0x75] = 0;
    D_80214F4C = 0;
    D_8021EEF4[0x78] = 0;
    D_8021EEF4[0x79] = 0x90;
    if (D_8021EEF4[0x61] == 0)
        D_8021EEF4[0x75] = 0x4C;
    else
        D_8021EEF4[0x75] = 0x4B;
}
