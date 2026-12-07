#include "game/battle_scene_color_internal.h"

extern u8 D_801976DA;
extern int D_801CEAB0;
extern u8 D_801936A7;
extern u8 D_8018F558;

u8 func_001FFCC8(void)
{
    int channel;

    if ((D_801976DA ^ 0x18) == 0) return 255;
    if (D_801CEAB0 == 0x3B && D_801936A7 == 0x20) return 128;
    if (D_801CEAB0 == 0x2E) return 210;
    if (uses_fixed_color(D_801CEAB0)) return 255;
    channel = (D_8018F558 * 128) / 255;
    return scaled_channel(channel);
}
