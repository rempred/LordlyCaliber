#include "overlays/descriptor_18_script_records.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB1F0;
extern u16 D_800E8100;
extern s32 D_80196F58, D_8022A82C;
extern u8 D_802305C4, D_802305C5;
extern void func_001BA4B0(u16 bits);
extern void func_001BA4FC(u16 bits);
extern void func_001BA548(u16 bits);
extern void func_001BA594(u16 bits);

void func_001C48B0(void)
{
    u8 *state = &D_802305C4;

    switch (*state) {
    case 0:
        D_802305C5 = 0;
        *state = 2;
        break;
    case 1:
        D_8022A82C = 0x32993829;
        *state = 3;
        break;
    case 2:
        if (D_802305C5) {
            if (D_80196F58 == 39) {
                D_8022A82C = 0x32993829;
                *state = 3;
                *func_001BBFFC(1) = 0;
                {
                    u16 *flags = &D_800E8100;
                    *flags |= 0x8000;
                }
            } else {
                func_0003fb94(&D_800EB1F0, 9);
            }
            D_802305C5 = 0;
        } else if (D_800E8100 & 0x8000) {
            D_802305C5 = 1;
            func_001BA4B0(0xFF3F);
            func_001BA4FC(0xFF3F);
            func_001BA548(0xFF3F);
            func_001BA594(0xFF3F);
        }
        break;
    }
    func_001BA4B0(0x4000);
    func_001BA4FC(0x4000);
    func_001BA548(0x4000);
    func_001BA594(0x4000);
    func_001BA4B0(0x1000);
}
