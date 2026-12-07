#include "game/combat_draw_commands.h"
#include "game/ovl02_texture.h"

#define FIELD COMBAT_DRAW_FIELD
#define MAX_ONE(n) ((n) < 1 ? 1 : (n))
#define DXT(n) ((2048 + MAX_ONE(n) - 1) / MAX_ONE(n))
#define LAST_TEXEL(n) ((n) < 2047 ? (n) : 2047)
#define TILE_MASKS(tile) ((tile) | FIELD(wrap_t, 18, 2) | FIELD(mask_t, 14, 4) | FIELD(wrap_s, 8, 2) | FIELD(mask_s, 4, 4))
#define LOAD_TEXTURE(load_size, render_size, words, last, line_bytes) { \
    COMBAT_DRAW_PAIR(0xFD000000 | FIELD(format, 21, 3) | ((load_size) << 19), (u32)pixels); \
    COMBAT_DRAW_PAIR(0xF5000000 | FIELD(format, 21, 3) | ((load_size) << 19), \
                     TILE_MASKS(0x07000000)); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 | FIELD(LAST_TEXEL(last), 12, 12) | FIELD(DXT(words), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000000 | FIELD(format, 21, 3) | ((render_size) << 19) | \
                     FIELD(((line_bytes) + 7) >> 3, 9, 9), TILE_MASKS(0)); \
    COMBAT_DRAW_PAIR(0xF2000000, 0 | FIELD((width - 1) * 4, 12, 12) | \
                     FIELD((height - 1) * 4, 0, 12)); \
}

void func_000E5170(u8 size, u8 *pixels, s32 format, u32 width, u32 height,
                   u8 mask_s, u8 mask_t, s32 wrap_s, s32 wrap_t)
{
    if (width == 0)
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    switch (size) {
    case 0:
        LOAD_TEXTURE(2, 0, width / 16, ((width * height + 3) >> 2) - 1, width >> 1);
        break;
    case 1:
        LOAD_TEXTURE(2, 1, width / 8, ((width * height + 1) >> 1) - 1, width);
        break;
    case 2:
        LOAD_TEXTURE(2, 2, width / 4, width * height - 1, width * 2);
        break;
    case 3:
        LOAD_TEXTURE(3, 3, width / 2, width * height - 1, width * 2);
        break;
    }
}
