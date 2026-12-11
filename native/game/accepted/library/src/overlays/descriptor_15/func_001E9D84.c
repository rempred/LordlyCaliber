#include "game/descriptor_15_draw_entry.h"

s32 func_001E9D84(const void *left, const void *right)
{
    Descriptor15DrawEntry *first = *(Descriptor15DrawEntry *const *)left;
    Descriptor15DrawEntry *second = *(Descriptor15DrawEntry *const *)right;

    if (first->depth < second->depth) return -1;
    if (first->depth > second->depth) return 1;
    if (first->y < second->y) return 1;
    if (first->y > second->y) return -1;
    return first - second;
}
