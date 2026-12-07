#ifndef OB64_DESCRIPTOR_18_LAYERED_IMAGE_H
#define OB64_DESCRIPTOR_18_LAYERED_IMAGE_H

#include "common/types.h"

typedef struct {
    u16 mask;
    u8 frame, ticks, repeat, pad05;
} ImageSlot;

typedef struct {
    s16 field00, x, y, start_x, start_y, target_x, target_y;
    u16 duration, elapsed;
    ImageSlot slots[16];
    u8 phase, ticks, frame;
} LayeredImage;

void func_001BC020(LayeredImage *record);
void func_001BD13C(LayeredImage *record);

#endif
