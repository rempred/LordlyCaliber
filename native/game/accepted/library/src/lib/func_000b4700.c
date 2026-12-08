#include "game/army_org.h"

void func_000b4700(s16 *x, s16 *y, s16 *w, s16 *h) {
    s32 mode = *(u16 *)(g_army_org_workspace + 0x182);
    u8 sub;
    if (mode == 3) {
        sub = *(g_army_org_workspace + 0x14D);
        if (sub == 1) {
            mode = 2;
        }
    } else if (mode == 4) {
        sub = *(g_army_org_workspace + 0x14D);
        if (sub == 2) {
            mode = 3;
        } else if (sub == 1) {
            mode = 2;
        }
    }
    switch (mode) {
        case 0:
        case 1:
        case 2:
            *x = 0x18;
            *y = 0x14;
            *w = 0x128;
            *h = 0x38;
            break;
        case 3:
            *x = 0x18;
            *y = 0x14;
            *w = 0x128;
            *h = 0x38;
            break;
        case 4:
            *x = 0x9A;
            *y = 0x14;
            *w = 0x128;
            *h = 0x42;
            break;
    }
}
