#include "game/descriptor_15_image_scene.h"

void func_001DC4D8(void)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    Descriptor15Resources *resources = &scene->animation.resources;
    s32 frame = resources->frame;
    u32 i;
    if (frame < 96) return;
    for (i = 0; i < resources->set->n; i++) {
        Descriptor15Slot *slot = resources->slots[i];
        if (slot == 0) continue;
        if (i >= 40 && i < 49) {
            if ((u32)(frame - 96) < 48) slot->index = 14;
            else if ((u32)(frame - 144) < 12) slot->index = 10;
            else slot->index = 6;
        } else if (i >= 31 && i < 40) {
            slot->index = (u32)(frame - 96) < 60 ? D_801B8BDC->color : 6;
        } else if ((i >= 158 && i < 176) || (i >= 176 && i < 194)) {
            if (frame >= 96) slot->index = 6;
        } else if (i >= 49 && i < 67) {
            if ((u32)(frame - 96) < 48) slot->index = 15;
            else if (frame >= 157) slot->index = 7;
            else slot->index = 8;
        } else if (i >= 67 && i < 85) {
            if ((u32)(frame - 96) < 48) slot->index = 15;
            else if (frame >= 157) slot->index = 7;
            else slot->index = 9;
        }
    }
}
