#include "common/types.h"
#include "game/ovl14_scene.h"
#include "game/ovl14_slot_callbacks.h"

extern s32 D_800E7A54;
extern u8 D_800E7A32, D_800E7A33;
extern u8 D_800E91D0[];
void memset_00023780(void *buffer, int bytes);
void func_0025FE4C(void);
void func_0029C9DC(void);

void func_002820C0(int slot)
{
    D_800E7A44.update = func_00282160;
    D_800E7A44.draw = func_002821DC;
    D_800E7A44.exit = func_00282294;
    D_800E7A44.size = 0x5C;
    D_800E7A54 = 0;
    D_800E7A32 |= 9;
    D_800E7A33 |= 1;
    memset_00023780(D_800E91D0, 0x5C);
    func_0025FE4C();
    func_0029C9DC();
}
