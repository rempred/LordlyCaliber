#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

extern u8 D_80196A32, D_80196A33;
extern u8 D_801A7887[], D_801A78D4[];
extern u8 *D_801A7894[];
void func_0007e4f0(void *palette, void *image, u16 width, u16 height, u16 index);
void func_0007e7ac(s32 x, s32 y, u16 index);
void func_00085684(s32 x, s32 y, u8 *text);
void func_000810dc(s32 x, s32 y, s32 number, s32 digits);

void func_00081380(s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_0007e4f0(D_80197AF8->buffer04 + 0x200, D_80197AF8->buffer04 + 0x11C8, 0x90, 0x18, 0);
    func_0007e7ac(x, y, 12);
    func_00085684(x + D_801A7887[D_80196A32], y + 3, D_801A7894[D_80196A32]);
    func_0007e4f0(D_801A78D4, D_80197AF8->buffer28, 0x50, 0x11, 0);
    func_000810dc(x + 112, y + 6, D_80196A33, -2);
}
