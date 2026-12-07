#include "game/ovl08_marker.h"
#include "game/ovl08_effect_record.h"

void func_001497D8(Ovl08Marker *marker) {
    u8 *o = (u8 *)marker;
    switch (o[7]) {
        case 0:
            (*(u16 *)((u8 *)(o) + (4))) = ((*(u16 *)((u8 *)(o) + (4))) & 0xFFEB) | 0x4008;
            D_801F95F8(1, (s32)o);
            o[7] = 1;
            break;
        case 1:
            if (!((*(u16 *)((u8 *)(o) + (4))) & 4)) {
                break;
            }
            *(*(u32 * *)((u8 *)(o) + (0))) &= ~1;
            o[7] = 2;
        case 2:
            o[0x31] &= 0xFE;
            break;
    }
}
