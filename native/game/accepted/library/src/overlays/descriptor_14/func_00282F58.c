#include "common/types.h"
#include "game/ovl14_scene.h"

void func_00208D80(void);
void func_00050614(void);
void func_002827EC(s32 selector, s32 value);
extern s8 D_801CFC70;
extern u16 D_8018F1A0;
extern u8 D_8022A7F0;

int func_00282F58(void)
{
    u16 *request;

    func_00208D80();
    func_00050614();
    D_801CFC70 = -1;
    if (D_8018F1A0 & 0x4000) {
        D_8022A7F0 = 1;
    } else {
        D_8022A7F0 = 0;
    }
    request = &D_8018F1A0;
    func_002827EC(-5, *request & 0xFFF);
    return *request + 1;
}
