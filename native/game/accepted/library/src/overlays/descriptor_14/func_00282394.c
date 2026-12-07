#include "game/resource_dispatcher.h"
#include "common/types.h"
#include "game/ovl14_scene.h"

void func_00019e10(void);
void func_0004ed30(void);
void func_0004eb90(void);
void func_0020BCE0(void);
void func_002AC11C(void);
extern s8 D_801CFC70;
extern u8 D_8022A981;

void func_00282394(int slot)
{
    func_00019e10();
    if (D_8022A981 == 2) {
        func_0004ed30();
        D_801CFC70 = 0;
        func_00281860();
    } else {
        func_0020BCE0();
        func_002AC11C();
        func_0029DA44(0);
        func_002ADF30();
        D_8022A981 = 0;
        func_0004eb90();
    }
}
