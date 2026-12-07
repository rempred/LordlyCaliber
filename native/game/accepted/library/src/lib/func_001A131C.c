#include "game/scenario_19c760.h"
#include "common/types.h"

extern s8 D_8021B3A4[][9];
extern u8 D_8021B4C0[];
extern u8 D_8021B4D6;

int func_001A131C(u8 slot, u8 mode)
{
    s8 base;
    int i;
    s8 *neighbors;
    if (slot < 9)
        base = 0;
    else if (slot < 18)
        base = 9;
    else
        return 0;
    neighbors = D_8021B3A4[slot - base];
    if (mode == 1) {
        for (i = 0; neighbors[i] != -1; i++) {
            if (D_8021B4C0[neighbors[i] + base] > mode)
                return 1;
        }
    } else {
        for (i = 0; neighbors[i] != -1; i++) {
            if (D_8021B4D6 != neighbors[i] + base && D_8021B4C0[neighbors[i] + base])
                return 1;
        }
    }
    return 0;
}
