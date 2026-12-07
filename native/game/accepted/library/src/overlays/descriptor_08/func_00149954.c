#include "game/ovl08_marker.h"
#include "game/ovl08_effect_record.h"

void func_00149954(Ovl08Marker *marker) {
    u8 *o = (u8 *)marker;
    switch (o[7]) {
        case 0:
            (*(u16 *)((u8 *)(o) + (4))) = ((*(u16 *)((u8 *)(o) + (4))) & 0xFFBF) | 0x6000;
            D_801F95F8(4, (s32)o);
            o[7] = 1;
            break;
        case 1:
            if (!((*(u16 *)((u8 *)(o) + (4))) & 0x40)) {
                break;
            }
            o[7] = 2;
        case 2:
            o[0x31] &= 0xFE;
            if (*(*(u32 * *)((u8 *)(o) + (0))) & 0x80000) {
                o[6] = 3;
                o[7] = 0;
            }
            break;
    }
}
