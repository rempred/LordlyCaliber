/*
 * Advance the campaign menu when the D_8019C91A delay expires.
 * Update fades, detect new button presses and refresh text and panel order.
 */
#include "game/ovl_17_menus.h"
extern u16 D_8019C91A;
void func_001C2938(void);
void func_001C2B30(void);
void func_001BF4DC(void);
void func_001C13E0(void);
void func_001BA140(void);
void func_0006ca74(void) {
    if (D_8019C91A != 0) {
        D_8019C91A--;
    }
    if (D_8019C91A == 0) {
        func_0006b488();
    }
    func_001C2938();
    func_001C2B30();
    func_001BF4DC();
    func_001C13E0();
    func_001BA140();
}
