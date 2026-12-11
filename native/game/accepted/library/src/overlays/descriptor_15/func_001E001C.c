#include "game/descriptor_15_image_scene.h"

extern s32 D_801B8BD0[], D_801B8BD8;
extern u8 D_801BA6E1, D_80187031, D_801936AA;
extern u16 g_state_slot_status;
extern u16 *D_800C4BBC;
void boot_resource_probe_dispatch_apply(s32 id);
void boot_resource_probe_finalize(s32 id);
s32 func_00046694(s32 mask);
void func_00048294(void);
s32 func_0004813c(s32 mask);
void func_000466f4(void);

void func_001E001C(void)
{
    if (D_801BA6E1 == 0) {
        s32 selection;
        boot_resource_probe_dispatch_apply(D_801B8BD0[D_801B8BDC->selection]);
        selection = D_801B8BD0[D_801B8BDC->selection];
        if (selection != 15) {
            D_80187031 = selection;
        } else if (func_00046694(0x80) == 0 && D_801B8BDC->entries[2].source != 0) {
            boot_resource_probe_finalize(D_801B8BD8);
        }
    }
    if (D_801BA6E1 != 0) {
        g_state_slot_status = 0x8004;
    } else if (D_801B8BDC->selection == 2) {
        g_state_slot_status = 3;
        D_800C4BBC[2] = 5;
    } else if (D_801936AA == 0x35) {
        D_800C4BBC[2] = 5;
        func_00048294();
        func_0004813c(1);
        func_000466f4();
        g_state_slot_status = 2;
    } else {
        g_state_slot_status = 0x8005;
    }
}
