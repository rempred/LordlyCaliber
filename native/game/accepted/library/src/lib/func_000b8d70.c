#include "game/army_org_window_calls.h"
u8 *D_801CC410(s32 id);
void D_801B1FE0(s32 unused, s32 window_address, u8 page);
void func_000b8d70(void) {
    if (D_801CC410(0x11) == ((void *)0)) {
        func_000b93d4(0x11, 8, D_801B1FE0, 0x144, 0xC8, 0x148, 0xE0, 0xD0, 0xC8, 0x128, 0xE0);
    }
}
