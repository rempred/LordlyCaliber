#include "overlays/descriptor_18_panels.h"
void D_8017C4B4(int);
void D_80179034(void *s, s32 x, s32 y);
extern u8 D_8022A1D8[];
extern inline ScriptPanel *Rec698Find(s32 id) {
    ScriptPanel *r = ((void *)0);
    s32 i;
    for (i = 0; i < 4; i++) {
        if (D_8022A698[i].panel != 0 && D_8022A698[i].panel == (Panel *)id) {
            r = &D_8022A698[i];
            break;
        }
    }
    return r;
}
void func_001C1D00(Panel *panel, s32 index) {
    ScriptPanel *r = Rec698Find((s32)panel);
    u16 x;
    if (r == ((void *)0)) {
        for (;;);
    }
    D_8017C4B4((*(s16 *)((u8 *)(r) + (0x16))));
    x = (*(u16 *)((u8 *)(r) + (0xA))) - (*(u16 *)((u8 *)(r) + (0x10))) / 2;
    func_001BDF84(x, (*(u16 *)((u8 *)(r) + (0xC))) - 11, x + (*(u16 *)((u8 *)(r) + (0x10))), (*(u16 *)((u8 *)(r) + (0xC))) + 10);
    D_80179034(D_8022A1D8, 0, 0);
    D_80179034((*(void * *)((u8 *)(r) + (4))), (*(s16 *)((u8 *)(r) + (0xA))) - (*(u16 *)((u8 *)(r) + (0xE))) / 2 + 8, (*(s16 *)((u8 *)(r) + (0xC))) - 8);
}
