#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_tasks.h"

extern u8 D_801B9508[];
void func_001E988C(s32 index, s32 alpha);
void func_001E9918(s32 previous, s32 index, s32 alpha, s32 blend);

void func_001E32E0(Descriptor15Frame *frame)
{
    Descriptor15Task *secondary;
    D_801969B0 = frame->matrices + gCardMatrixCount;
    D_80197178 = frame->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B9508);
    secondary = D_801B94B8->secondary;
    if (secondary != 0) {
        s16 *fade = (s16 *)((u8 *)secondary + 0x18);
        if (fade[0] == 0) {
            func_001E988C(0, fade[4]);
        } else if (fade[5] < 255) {
            func_001E9918(fade[0] - 1, fade[0], 200, fade[5]);
        } else {
            func_001E988C(fade[0], fade[4]);
        }
    }
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
    func_001E1E78(D_801B94B8->task);
}
