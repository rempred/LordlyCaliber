#ifndef OB64_GAME_OVL00_IMAGE_LAYOUT_H
#define OB64_GAME_OVL00_IMAGE_LAYOUT_H

#include "common/types.h"

/* The first B5 part follows the eight-byte image header. */
typedef struct ImagePart {
    s16 x, y;
    u16 width, height;
    u32 size;
    struct ImagePart *next;
} ImagePart;

typedef struct {
    u16 magic;
    u8 format, count;
    u16 width, height;
} ImageHeader;

/* In a single-image header byte 3 selects the row stride. */
typedef struct {
    u16 magic;
    u8 format, size_code;
    u16 width, height;
} SingleImageHeader;

#endif
