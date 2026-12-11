#ifndef OB64_GAME_DESCRIPTOR_15_PALETTE_H
#define OB64_GAME_DESCRIPTOR_15_PALETTE_H

#include "game/descriptor_15_image_slots.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 x, y;
    u8 field04, alpha;
    u8 field06[2], flags;
} PalettePosition;

typedef struct {
    s16 x, y;
    u8 field04, alpha;
    u8 field06[2];
    s32 number;
    u8 flags;
} NumberPosition;

extern u8 *D_801B989C;

static inline void rotate_palette(u16 *palette, s16 first, s16 last_index)
{
    s16 index;
    u16 saved = palette[last_index];
    for (index = last_index; index > first; index--) {
        palette[index] = palette[index - 1];
    }
    palette[first] = saved;
}

#endif
