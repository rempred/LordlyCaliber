#ifndef OB64_OVL16_RECTANGLE_H
#define OB64_OVL16_RECTANGLE_H
#include "game/ovl16_list.h"

#define OVL16_POSITIVE(value) ((s16)(value) > 0 ? (s16)(value) : 0)
#define OVL16_COORD(value) ((u32)OVL16_POSITIVE((value) * 4) & 0xFFF)
#define OVL16_MIN_ZERO(value) ((value) < 0 ? (value) : 0)
#define OVL16_CLIP(value, step) OVL16_MIN_ZERO(((s16)((value) * 4) * (step)) >> 7)

#define OVL16_RECT(x0, y0, x1, y1, s, t, ds, dt) { \
    s32 textureS; \
    Ovl16Gfx *rect = gTitleCardDisplayListCursor++; \
    Ovl16Gfx *origin; \
    Ovl16Gfx *scale; \
    textureS = (s); \
    rect->command = 0xE4000000 | (OVL16_COORD(x1) << 12) | OVL16_COORD(y1); \
    rect->argument = (OVL16_COORD(x0) << 12) | OVL16_COORD(y0); \
    origin = gTitleCardDisplayListCursor++; \
    origin->command = 0xE1000000; \
    origin->argument = ((u32)(u16)(((s16)((x0) * 4) < 0) ? textureS - OVL16_CLIP(x0, ds) : textureS) << 16) | \
                       (u16)((t) - (((y0) * 4) < 0 ? OVL16_CLIP(y0, dt) : 0)); \
    scale = gTitleCardDisplayListCursor++; \
    scale->command = 0xF1000000; \
    scale->argument = ((u32)(ds) << 16) | (u16)(dt); \
}
#endif
