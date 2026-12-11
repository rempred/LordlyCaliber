#include "game/descriptor_15_frame.h"

extern u8 D_801B9968[];
void func_001EC184(void);
void func_001ECF34(void);

void func_001ED108(Descriptor15Frame *buffers)
{
    D_801969B0 = buffers->matrices + gCardMatrixCount;
    D_80197178 = buffers->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B9968);
    gCardMatrixCount += D_801969B0 - (buffers->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (buffers->vertices + D_800E79E0);
    func_001EC184();
    func_001ECF34();
}
