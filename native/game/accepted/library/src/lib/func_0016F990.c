#include "game/scenario_loader_165fc0.h"
#include "common/types.h"
#include "game/stage_map_camera.h"

extern u16 *D_800C4BDC, *D_801F0CA0;
extern u8 *D_801F0CB0[];
extern s32 D_801F3658, D_801F1074, D_801F0DE8;
extern void *D_8018F58C;
extern u8 D_80210219, D_801F105F[];
void func_00167C30(void);
void func_0015DF10(u32 sound);

void func_0016F990(void)
{
    u8 *unit;
    /* Retail reserves unused space below the saved return address. */
    u32 frame_words[4];
    if ((*D_800C4BDC & D_801F0CA0[0]) || (*D_800C4BDC & D_801F0CA0[1])) {
        unit = D_801F0CB0[D_801F3658];
        if (*(u32 *)unit & 0x40) {
            unit = D_801F0CB0[D_801F1074];
            D_801F3658 = D_801F1074;
        }
        func_0010D484(*(float *)(unit + 8), *(float *)(unit + 12),
                      *(float *)(unit + 16), D_8018F58C, 0x2F);
        D_801F0DE8 = 0;
        func_00167C30();
        D_80210219 = 0x11;
        func_0015DF10(6);
    } else if (*D_800C4BDC & D_801F0CA0[15]) {
        D_801F105F[0] ^= 1;
        func_0015DF10(6);
    }
}
