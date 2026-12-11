#include "game/descriptor_15_image_scene.h"

extern s32 D_801B8B30[][2];
SizeCE *func_001DD48C(void);

static inline Descriptor15ImageEntry *entry_at(u32 slot)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    return &scene->entries[slot];
}

void func_001DECCC(void)
{
    u32 index;

    for (index = 0; index < 3; index++) {
        Descriptor15ImageEntry *entry = &D_801B8BDC->entries[index + 6];
        entry->image = func_001DD48C();
        entry->x = D_801B8B30[index][0];
        entry->y = D_801B8B30[index][1];
        entry->top = entry->y - 11;
        entry->bottom = entry->y + 68;
        entry->left = entry->x - 3;
        entry->right = entry->x + 114;
        entry->source = entry_at(index)->source;
        func_001DE604(entry->source, entry->image, entry->x, entry->y, 0, 1);
        func_001DDCA4(entry);
        func_001DE18C(entry, index);
        if (entry->image != 0) {
            *descriptor15_image_slot(index + 16) = entry->image;
        }
    }
}
