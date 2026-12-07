#ifndef OB64_DISPATCH_COLOR_H
#define OB64_DISPATCH_COLOR_H

#include "common/types.h"

typedef struct {
    s32 channels[4];
} DispatchColor;

s32 func_002B7B40(s32 start, s32 vertex_address, u8 *record, DispatchColor *first,
                  DispatchColor *second, s32 width);

#endif
