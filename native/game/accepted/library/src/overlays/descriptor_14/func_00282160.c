#include "game/loader_scene.h"
#include "common/types.h"
#include "game/ovl14_scene.h"

extern u8 D_8022A998;
extern u8 D_800E7A32;
void func_002A0680(void);
u8 func_002836BC(void);

void func_00282160(int slot)
{
    if (D_8022A998 == 1) {
        u8 *flags = &D_800E7A32;
        D_8022A998 = 0;
        *flags |= 2;
    }
    func_002A0680();
    if ((u8)(func_002836BC() ^ 0xD7) == 0) {
        u8 *flags = &D_800E7A32;
        *flags |= 2;
    }
    func_002A6E50();
}
