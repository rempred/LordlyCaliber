#include "game/ovl09_menu.h"

u8 func_00155D58(MenuEntry *a, u8 id) {
    s8 j = -1;
    u32 i = 0;
    MenuEntry *r;
    do {
        r = &a[(u8)i];
        if (r->group == id) {
            j++;
        }
        i++;
    } while (j != (s8)D_80213670->position);
    return (*(u8 *)((u8 *)(r) + (3)));
}
