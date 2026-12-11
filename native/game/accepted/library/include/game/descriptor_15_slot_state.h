#ifndef OB64_DESCRIPTOR_15_SLOT_STATE_H
#define OB64_DESCRIPTOR_15_SLOT_STATE_H

#include "game/descriptor_15_image.h"

typedef union {
    struct { s16 x, y, mode; } row;
    struct { float x, y, rate; s32 field0C, field10; } motion;
    u8 bytes[32];
} Descriptor15SlotState;

typedef struct {
    SizeCE *data;
    Descriptor15SlotState state;
} Descriptor15SceneSlot;

extern Descriptor15SceneSlot *D_801B80C0;

#endif
