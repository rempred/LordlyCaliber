#ifndef OB64_DESCRIPTOR_15_IMAGE_STATE_H
#define OB64_DESCRIPTOR_15_IMAGE_STATE_H

#include "game/descriptor_15_image.h"

typedef struct {
    u8 prefix[0x1100];
    float eye[3];
    s32 field110C;
    s32 frame;
    s16 field1114, field1116;
    float field1118;
    u8 pad111C[4];
    SizeCE *images[2];
} Descriptor15ImageState;

extern u8 *D_801B8488;
extern Descriptor15ImageState *D_801B848C;

#endif
