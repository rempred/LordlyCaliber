#ifndef OB64_DESCRIPTOR_15_POSE_KEY_H
#define OB64_DESCRIPTOR_15_POSE_KEY_H

#include "common/types.h"

/* The decoder in func_001D143C.c writes this layout through its fourth argument. */
typedef struct {
    s32 a, b, c, d, e, f;
    float sx, sy;
    u8 index;
} KeyOut1CE;

s32 func_001D1554(s32 id, s32 animation, u32 index, KeyOut1CE *out);

#endif
