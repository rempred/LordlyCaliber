#ifndef OB64_DESCRIPTOR_15_SPRITE_H
#define OB64_DESCRIPTOR_15_SPRITE_H

#include "common/types.h"

typedef struct {
    s32 id;
    u32 key, *chunks;
    s32 selector, field10, element;
    u32 count, field1C, field20, field24;
    u8 *allocation, *end;
    u32 field30;
    void **parts;
    u32 *offsets38, *offsets3C;
    u32 count40, count44;
    u8 *source, *attributes, *palette_indices, *timers;
    u16 *palettes;
} Descriptor15Sprite;

extern void *D_801BA6F8;

Descriptor15Sprite *func_001D5894(Descriptor15Sprite *sprite, s32 first, s32 second,
                                  s32 selector, s32 fourth, s32 equipment);

#endif
