#include "game/army_org_window_calls.h"
u8 *D_801CC410(s32 id);
void D_801CC684(u8 *w, void (*f)(s32, s32, u8), s32 a, s32 b, s32 c, s32 d);
void D_801B4AF4(s32, s32, u8);
void D_801B577C(s32 unused, s32 window_address, u8 page);
void func_000b89ec(void) {
    u8 *w = D_801CC410(0);
    if (w != ((void *)0)) {
        D_801CC684(w, D_801B4AF4, (s16)(*(s32 *)((u8 *)(w) + (0xC))), (s16)(*(s32 *)((u8 *)(w) + (0x10))),
                                 (s16)((*(s32 *)((u8 *)(w) + (0xC))) + 0x82), (s16)((*(s32 *)((u8 *)(w) + (0x10))) + 0x30));
        func_000b93d4(2, 10, D_801B577C, 0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x44);
    }
}
