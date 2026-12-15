#ifndef GAME_CAMERA_F63_VIEW_H
#define GAME_CAMERA_F63_VIEW_H

#include "common/mus_types.h"

typedef struct {
    float fov;
    unsigned char unk04[0x10];
    float eye[3];
    float at[3];
    float up[3];
} CamF63;
s32 func_000f7b70(CamF63 *c, f32 x, f32 y, f32 *out);
#endif
