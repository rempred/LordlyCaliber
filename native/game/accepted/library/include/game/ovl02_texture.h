#ifndef OB64_GAME_OVL02_TEXTURE_H
#define OB64_GAME_OVL02_TEXTURE_H

#include "common/types.h"
#include "game/texture_load_calls.h"

typedef struct {
    u8 field00, palette_count, format, texel_size;
    u16 width, height;
    u8 pixels[0];
} OverlayTexture;

extern const s32 D_8019E1B0[];
void func_000E5170(u8 size, u8 *pixels, s32 format, u32 width, u32 height,
                   u8 mask_s, u8 mask_t, s32 wrap_s, s32 wrap_t);
void func_000E5780(u8 *image);


#define TEXTURE_DIMENSION_MASK(mask, span, dimension) do { \
    (mask) = 0; \
    for ((span) = 1; (u32)(span) < (u32)(dimension); (span) <<= 1) \
        (mask)++; \
} while (0)

#endif
