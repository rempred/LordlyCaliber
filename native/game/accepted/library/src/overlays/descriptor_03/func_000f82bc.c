#include "game/boot_state_slot_callbacks.h"
#include "game/rdp_setup_displaylist.h"

extern s16 D_800E7A36;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
extern u8 *D_801AD100;
extern void *gTitleCardDisplayListCursor;
void func_00008A74(s16 a, s16 b, s16 c, s16 d);
void func_000f82bc(int slot);
void func_000f82bc(int slot) {
    func_00008A74(D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);
    emit_rdp_setup_displaylist((Gfx **)&gTitleCardDisplayListCursor, (Fade *)(D_801AD100 + 4));
}
