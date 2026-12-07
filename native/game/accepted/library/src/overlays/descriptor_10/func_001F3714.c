#include "game/panel_constructor.h"
u16 D_801794C8(signed char *a);
void D_8017C4B4(int);
void D_80179034(void *text, s32 x, s32 y);
void func_001F3714(Panel *panel, s32 i) {
    u8 *o = (u8 *)panel;
    u16 w = D_801794C8(*(signed char **)((u8 *)(*(u8 **)((u8 *)(o) + (0xD0))) + (0x530)));
    s32 x;
    x = (270 - w) / 2;
    D_8017C4B4(((s16 *)(o + 0x18))[i]);
    D_80179034((void *)(*(signed char **)((u8 *)(*(u8 **)((u8 *)(o) + (0xD0))) + (0x530))), (*(s32 *)((u8 *)(o) + (0x2C))) + x, (*(s32 *)((u8 *)(o) + (0x30))) + 1);
}
