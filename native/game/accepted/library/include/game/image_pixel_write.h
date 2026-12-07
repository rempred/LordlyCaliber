#ifndef GAME_IMAGE_PIXEL_WRITE_H
#define GAME_IMAGE_PIXEL_WRITE_H

#include "common/types.h"

void func_002023A4(u8 *image, u16 *palette, u32 format, u32 size, u32 width, u32 height,
                   u32 x, u32 y, u32 color);
void D_801BEF14(u8 *image, u16 *palette, u32 format, u32 size, u32 width, u32 height,
                u32 x, u32 y, u32 color);

#endif
