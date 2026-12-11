#include "common/types.h"

extern s32 osTvType;
void func_00025b80(float scale);
void func_00025f30(u8 black);

void func_00019fe4(u8 active)
{
    if (osTvType == 0) {
        if (active == 1) {
            func_00025b80(1.0f);
        } else {
            func_00025b80(0.833f);
        }
    }
    func_00025f30(active);
}
