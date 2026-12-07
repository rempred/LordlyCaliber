typedef unsigned char u8;
typedef signed int s32;
extern u8 D_801AD5A0[];
#include "game/boot_mode_message_fields.h"
int func_0000735C(unsigned short, void *, short, short, unsigned short, unsigned short, unsigned short);
void func_0004973c(void) {
    func_00003564(0, 10, 10, 0x100, 10, 0x200, 0x2000);
    func_0000735C(0xC000, D_801AD5A0, 0, 0, 0x13F, 0xEF, 0xF000);
}
