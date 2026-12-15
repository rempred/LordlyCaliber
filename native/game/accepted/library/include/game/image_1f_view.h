#ifndef GAME_IMAGE_1F_VIEW_H
#define GAME_IMAGE_1F_VIEW_H

#include "common/types.h"

typedef struct {
    unsigned char unk0[4];
    unsigned short w;
    unsigned short h;
} Size1F;
void func_001F8DDC(Size1F *img, s32 s, s32 t, s32 w, s32 h, s32 x, s32 y);
#endif
