#include "game/ovl_17_records.h"
extern u8 D_8019C8E8;
extern u16 gCardMatrixCount;
void func_0006cd98(u8 *o) {
    if (D_8019C8E8 == 0) {
        Rec699 *r = func_0006cae0(&(*(Rec699 * *)((u8 *)(o) + (8)))[gCardMatrixCount]);
        gCardMatrixCount += r - &(*(Rec699 * *)((u8 *)(o) + (8)))[gCardMatrixCount];
    }
}
