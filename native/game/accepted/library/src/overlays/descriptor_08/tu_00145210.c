#include "game/ovl08_marker.h"

typedef struct {
    s32 class_id;
    s32 image;
} ClassImage;

extern ClassImage D_801FCF40[];
extern u8 D_801FCE94[];
extern s32 D_801FCD50[];

s32 func_00145210(s32 class_id, s32 mode)
{
    s32 image = -1;
    u32 i;
    if (mode) {
        for (i = 0; i < 5; i++) {
            if (D_801FCF40[i].class_id == class_id) {
                image = D_801FCF40[i].image;
                break;
            }
        }
    } else {
        image = D_801FCD50[D_801FCE94[class_id]];
    }
    return image;
}

s32 func_00145280(s32 class_id)
{
    return class_id == 0x87;
}
