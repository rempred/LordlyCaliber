#ifndef OB64_GAME_LOADER_2447A0_TEXTURE_H
#define OB64_GAME_LOADER_2447A0_TEXTURE_H
#include "common/types.h"
#include "game/combat_draw_commands.h"

extern u32 func_00201E38(s32 format, u32 width);
extern u32 func_00201E9C(s32 format, u32 width);
typedef struct { u8 first[2], type, format; u16 width, height; } TextureHeader;
#define IMG_WIDTH(image) (((TextureHeader *)(image))->width)
#define IMG_HEIGHT(image) (((TextureHeader *)(image))->height)
#define TILE_WIDTH(image) func_00201E9C((image)[3], IMG_WIDTH(image))
#define NONNEG(v) ((v) > 0 ? (v) : 0)
#define NONPOS(v) ((v) < 0 ? (v) : 0)
#define QUARTER_COORD(v) ((u32)NONNEG((s16)(v)) & 0xFFF)
#define TEXTURE_START(v, origin) (((v) << 5) - ((origin) < 0 ? NONPOS(((s16)(origin) * 1024) >> 7) : 0))
#define DRAW_STRIP(left, top, right, bottom, s, t) { \
    COMBAT_DRAW_PAIR(0xE4000000 | (QUARTER_COORD(right) << 12) | QUARTER_COORD(bottom), \
                     (QUARTER_COORD(left) << 12) | QUARTER_COORD(top)); \
    COMBAT_DRAW_PAIR(0xE1000000, (((u32)TEXTURE_START(s, (s16)(left)) & 0xFFFF) << 16) | \
                                 (TEXTURE_START(t, top) & 0xFFFF)); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
}
#endif
