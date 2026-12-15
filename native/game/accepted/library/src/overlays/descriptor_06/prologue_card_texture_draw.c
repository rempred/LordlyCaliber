/*
 * Draw a prologue card at the scripted width and opacity.
 * Use the four alpha values in D_801B3690 for both the offset pass
 * and the main image.
 */
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"
#include "common/types.h"

extern CombatDrawCommand D_801B3618[];
extern u8 D_801B3690[];
void func_0004d1c0(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t, s32 unused, u8 *color);
void func_000e48f0(void);
typedef struct {
    u8 header[4];
    u16 width, height;
    u8 pixels[1];
} Texture;

#define EXTENT(n) ((((n) - 1) * 4) & 0xFFF)
#define TILE_END ((EXTENT(texture->width) << 12) | EXTENT(texture->height))
#define TILE_LINE (0xF5880000 | ((((texture->width + 7) >> 3) & 0x1FF) << 9))

void func_000fb104(float width, float alpha, s32 image, s32 x, s32 y)
{
    Texture *texture;
    if ((width == 0.0f) | (alpha == 0.0f))
        return;
    if (width > 1.0f) width = 1.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    D_801B3690[3] = alpha * 3.0f < 1.0f ? alpha * 3.0f * 255.0f : 255;
    D_801B3690[7] = alpha * 255.0f;
    D_801B3690[11] = alpha * 255.0f;
    D_801B3690[15] = alpha * 3.0f < 1.0f ? alpha * 3.0f * 255.0f : 255;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B3618);
    texture = boot_command_stream_dispatch(0x0209A7B4, 0, -4, image);
    COMBAT_DRAW_PAIR(0xFD880000 | ((texture->width - 1) & 0xFFF), (u32)texture->pixels);
    COMBAT_DRAW_PAIR(TILE_LINE, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF4000000, ((EXTENT(texture->width) << 12) | 0x07000000) | EXTENT(texture->height));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(TILE_LINE, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, TILE_END);
    func_0004d1c0((x + 1), y + 1, (x + 1) + width * texture->width, (y + 1) + texture->height,
                  0, 0, 0, D_801B3690);
    COMBAT_DRAW_PAIR(0xFA000000, 0xDCDCDCFF);
    func_0004d1c0(x, y, x + width * texture->width, y + texture->height, 0, 0, 0, D_801B3690);
    func_000e48f0();
}
