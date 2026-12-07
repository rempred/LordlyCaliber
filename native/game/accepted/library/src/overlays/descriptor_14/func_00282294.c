#include "common/types.h"
#include "game/ovl14_scene.h"

void func_00019e10(void);
u8 func_002836BC(void);
void func_0004ed30(void);
extern s8 D_801CFC70;

void func_00282294(int slot)
{
    func_00019e10();
    if ((u8)(func_002836BC() ^ 0xD7) == 0) {
        func_0004ed30();
        D_801CFC70 = 0;
        func_00281860();
    } else {
        func_00282394(slot);
    }
}
