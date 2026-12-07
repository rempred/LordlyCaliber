#ifndef OB64_DISPATCH_PATH_H
#define OB64_DISPATCH_PATH_H

#include "common/types.h"

typedef struct DispatchPath {
    s16 endpoints[4], angle;
    u16 field0A;
    float length;
    u8 fields10[8];
    s32 count;
    u8 fields1C[4];
    s32 anchors[16], percent, selected;
    float *x, *y;
} DispatchPath;

void func_002B669C(float *x, float *y, s32 count, DispatchPath *path);
float func_002B6FE4(float *point_x, float *point_y, s32 count);
s16 func_002B6F40(float x, float y, float *point_x, float *point_y, s16 count);

#endif
