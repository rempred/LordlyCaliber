#include "game/scenario_17f9c0.h"

extern u8 D_80214A68;
extern u8 D_8021E120[];

void func_0017F9C0(void)
{
    if (D_80214A68 == 0) {
        func_0017FA04();
        D_8021E120[0] = 0;
        D_80214A68++;
    }
}
