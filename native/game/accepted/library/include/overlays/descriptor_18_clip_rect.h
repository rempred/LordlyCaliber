#ifndef OB64_DESCRIPTOR_18_CLIP_RECT_H
#define OB64_DESCRIPTOR_18_CLIP_RECT_H

#include "common/types.h"

typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
} Rect1BB;
typedef struct {
    s32 count;
    Rect1BB rects[30];
} RectList;

extern RectList D_8022A720;
extern s16 D_8022A71E;

void func_001C23EC(s16 *edges);
s32 func_001C22F0(Rect1BB *, Rect1BB *, Rect1BB *);

#endif
