#include "game/descriptor_15_image_scene.h"

void *boot_resource_probe_dispatch_result_build(s32 id);
extern s32 D_801B8BD0[];
extern u8 D_801B8C78[], D_80187031;

static inline void *entry_source(s32 index)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    u32 offset = (u32)index * sizeof(scene->entries[0]);
    u32 field_offset = (u8 *)scene->entries - (u8 *)scene;
    return ((Descriptor15ImageEntry *)((u8 *)(offset + (u32)scene) + field_offset))->source;
}

void func_001DF5F4(void)
{
    u32 index;
    u8 *record;
    s32 active;
    s32 color;

    for (index = 0; index < 3; index++) {
        void **destination = &D_801B8BDC->entries[index].source;
        void *source = boot_resource_probe_dispatch_result_build(D_801B8BD0[index]);
        *destination = source;
        if (source != 0) D_801B8BDC->values[index] = D_801B8C78[index];
        else D_801B8BDC->values[index] = -1;
    }
    if (D_80187031 >= 2) D_80187031 = 0;
    if (entry_source(D_80187031) == 0) D_80187031 ^= 1;
    active = D_801B8BDC->entries[2].source ? 2 : D_80187031;
    record = entry_source(active);
    color = 11;
    if (record != 0) {
        u8 kind = record[0];
        if (record[2] == 0x35) kind++;
        switch (kind) {
        case 0:
        case 1:
        case 2: color = 11; break;
        case 3: color = 12; break;
        case 4: color = 13; break;
        default: color = 11; break;
        }
    }
    D_801B8BDC->color = color;
    D_801B8BDC->previous = -1;
    D_801B8BDC->selection = -1;
}
