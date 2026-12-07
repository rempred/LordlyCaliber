#include "game/ovl09_menu.h"

u8 func_00155D14(MenuEntry *r, u8 k) {
    u8 n = 0;
    u8 i = 0;
    MenuEntry *e;
    do {
        e = &r[i];
        if (e->group == k) {
            n++;
        }
        i++;
    } while (e->end != -1);
    return n;
}
