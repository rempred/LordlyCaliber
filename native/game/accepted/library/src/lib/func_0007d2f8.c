#include "game/cold_boot_loader_panels.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB240;

void func_0007d2f8(s32 key, u16 kind)
{
    if ((key & 0xF000) == 0x6000) {
        func_0003fb94(&D_800EB240, 9);
    } else if ((key & 0xF000) == 0x7000) {
        func_0003fb94(&D_800EB240, 6);
    }
    func_00054e24(key, kind, 0x98, 0xAC, 0xA8, 0xBC, 0x1C, 0xA0, 0x124, 0xC8);
}
