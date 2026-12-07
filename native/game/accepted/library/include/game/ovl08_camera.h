#ifndef OB64_OVL08_CAMERA_H
#define OB64_OVL08_CAMERA_H
#include "common/types.h"

typedef struct {
    float field_of_view, pad_04[2], far_clip, pad_10;
    float eye[3], at[3], up[3];
} Ovl08Camera;

void func_00147FF4(Ovl08Camera *camera);
void func_00148E20(u8 mode, Ovl08Camera *camera);
void D_801F6E14(Ovl08Camera *camera);
void D_801F7C40(u8 mode, Ovl08Camera *camera);
#endif
