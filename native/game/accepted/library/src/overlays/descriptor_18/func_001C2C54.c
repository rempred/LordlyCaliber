#include "game/panel_constructor.h"
extern u8 D_8022A820;
extern u8 D_8022A834;
extern s16 D_8022A832;
void func_001C2CE4(Panel *panel, s32 index);
void func_001C2C54(void) {
    D_8022A820 = 0;
    D_8022A834 = 8;
    D_8022A832 = 0;
    D_8017C074(0x5501, 0x13, func_001C2CE4, 0, 0, 0, 0);
}
