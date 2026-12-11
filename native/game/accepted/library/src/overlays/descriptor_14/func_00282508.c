#include "game/boot_state_slot_callbacks.h"

typedef unsigned char u8;
typedef signed short s16;
extern u8 D_800E7A32;
extern u8 *g_cutscene_fade_state;
void func_00282508(int slot);
void func_00282508(int slot) {
    u8 *f = g_cutscene_fade_state;
    if (f == ((void *)0)) {
        return;
    }
    if (f[7] == 1) {
        u8 *flags = &D_800E7A32;
        *flags |= 2;
        return;
    }
    if (f[7] == 2) {
        f[7] = 0;
    }
    if (*(s16 *)f > 0) {
        s16 n = *(s16 *)f - 1;
        f[8] = f[9] + (f[0xA] - f[9]) * n / *(s16 *)(f + 2);
        *(s16 *)f = n;
    }
}
