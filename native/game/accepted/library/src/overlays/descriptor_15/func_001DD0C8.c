#include "game/descriptor_15_image_scene.h"

extern s32 D_801B8BE8;

void func_001DD0C8(void)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    Descriptor15Slot *slot;
    s32 index;

    D_801B8BE8 = -1;
    for (index = 0; index < 7; index++) {
        slot = D_801B8BDC->slots[index];
        if ((u32)(scene->animation.resources.frame - 96) < 46) {
            if ((u32)((u16)slot->top - 2) < 2 || slot->top == 6) {
                continue;
            }
        }
        if (slot != 0 && slot->transform->scale != 0.0f) {
            slot->draw(slot);
        }
    }
    for (index = D_801B8BDC->last_slot; index >= 7; index--) {
        slot = D_801B8BDC->slots[index];
        if (slot != 0 && slot->transform->scale >= 0.8f) {
            slot->draw(slot);
        }
    }
}
