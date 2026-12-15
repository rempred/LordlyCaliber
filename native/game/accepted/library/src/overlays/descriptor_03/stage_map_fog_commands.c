/*
 * Emit fog depth and color commands for the map display list.
 * Modulate the light color by the day angle and the scene brightness.
 */
#include "common/types.h"
#include "game/combat_draw_commands.h"

extern double sin(double);
extern const double D_801AD248, D_801AD250, D_801AD258;
extern void *D_801ABA58;
#define D_801ABA58 ((u8 *)D_801ABA58)
extern u8 D_8018F557, D_8018F558, D_8018F559;
extern u16 D_8018F542, D_8018F544;
extern u32 D_8018F530;

#define CLAMP_CHANNEL(value) ({ \
    u8 component = (value); \
    if (component < 32) component = 32; \
    component; \
})

void func_000F1A40(void)
{
    float phase = *(float *)(D_801ABA58 + 0x12C);
    float scale = sin(phase * D_801AD248) * D_801AD250 + D_801AD258;
    u32 red, green, blue;
    u16 nearPlane;
    s32 span;
    if (scale > 0.9f) scale = 0.9f;
    else if (scale < 0.55f) scale = 0.55f;
    red = (u32)(D_8018F557 * scale);
    green = (u32)(D_8018F558 * scale);
    blue = (u32)(D_8018F559 * scale);
    nearPlane = D_8018F542;
    span = D_8018F544 - nearPlane;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDB080000, ((u32)(128000 / span) << 16)
                     | (u16)(((500 - nearPlane) * 256) / span));
    {
        CombatDrawCommand *packet;
        u32 level;
        packet = g_display_list_cursor++;
        packet->first = 0xF8000000;
        level = D_8018F530;
        packet->second = (u32)CLAMP_CHANNEL((red * level) >> 16) << 24
                       | (u32)CLAMP_CHANNEL((green * level) >> 16) << 16
                       | (u32)CLAMP_CHANNEL((blue * level) >> 16) << 8 | 255;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
