#include "game/dispatch_color.h"

extern DispatchColor D_80243D58;
extern DispatchColor D_80243D68;
void func_002B7D50(u8 *o, s32 k) {
    DispatchColor c1 = D_80243D58;
    DispatchColor c2 = D_80243D68;
    s32 w = 0x20;
    s32 base;
    s32 x;
    switch (o[0x83]) {
        case 0:
            break;
        case 1:
            c1.channels[0] = 0xFF;
            c1.channels[1] = 0x32;
            c1.channels[2] = 0x32;
            c2.channels[0] = 0xFF;
            c2.channels[1] = 0x32;
            c2.channels[2] = 0x32;
            break;
        case 2:
            c1.channels[0] = 0x32;
            c1.channels[1] = 0xFF;
            c1.channels[2] = 0x64;
            c2.channels[0] = 0x32;
            c2.channels[1] = 0xFF;
            c2.channels[2] = 0x64;
            break;
        case 3:
            c1.channels[0] = 0xC8;
            c1.channels[1] = 0x64;
            c1.channels[2] = 0xB4;
            c2.channels[0] = 0xC8;
            c2.channels[1] = 0x64;
            c2.channels[2] = 0xB4;
            break;
    }
    base = (*(s16 *)((u8 *)(o) + (0x80)));
    base *= 2;
    for (x = -0x82; x < ((*(s32 *)((u8 *)(o) + (0x58))) + w) * 2; x += 0x82) {
        func_002B7B40(base + x, (*(s32 *)((u8 *)(o + k * 4) + (0))) + (base + x) * 16, o, &c1, &c2, w);
    }
}
