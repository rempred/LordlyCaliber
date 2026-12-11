#include "game/descriptor_15_image_scene.h"

extern s32 D_801B8B30[][2];

void func_001DEB10(s32 index)
{
    Descriptor15ImageEntry *entry = &D_801B8BDC->entries[index];
    entry->image = func_001DD220(index >= 3, index < 2);
    entry->x = D_801B8B30[index][0];
    entry->y = D_801B8B30[index][1];
    entry->top = entry->y - 12;
    entry->left = entry->x - 2;
    entry->right = entry->x + 113;
    entry->bottom = entry->y + 74;
    if ((u32)index < 3) {
        func_001DE604(entry->source, entry->image, entry->x, entry->y, 0, 2);
        func_001DDCA4(entry);
        func_001DE18C(entry, index);
    } else {
        SizeCE *base = func_001CED40(0x39A1B0, index + 4);
        SizeCE *left = func_001CED40(0x39A1B0, 14);
        SizeCE *right = func_001CED40(0x39A1B0, 15);
        func_001DC1CC(entry->image, base, entry->x, entry->y);
        func_001DC1CC(entry->image, left, entry->x + 3, entry->y - 36);
        func_001DC1CC(entry->image, right, entry->x + 56, entry->y - 4);
        resource_free(right);
        resource_free(left);
        resource_free(base);
    }
    if (entry->image != 0) {
        *descriptor15_image_slot(index + 8) = entry->image;
    }
}
