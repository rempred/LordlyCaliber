#include "game/descriptor_15_draw_entry.h"

extern float D_801B954C, D_801B9554, D_801B9558, D_801B9560;
void func_00020d40(float view[4][4], float, float, float, float, float, float, float, float, float);

void func_001E87F4(Descriptor15DrawQueue *queue)
{
    float view[4][4];
    u32 index;

    func_00020d40(view, D_801B954C, 0.0f, D_801B9554, D_801B9558, 0.0f, D_801B9560, 0.0f, 1.0f, 0.0f);
    for (index = 0; index < queue->count; index++) {
        Descriptor15DrawEntry *entry = queue->entries[index];
        entry->depth = view[0][2] * entry->x + view[1][2] * entry->y +
                       view[2][2] * entry->z + view[3][2];
    }
    if (queue->count) {
        func_001E8504(queue->entries, sizeof(queue->entries[0]), queue->count, func_001E9D84);
    }
}
