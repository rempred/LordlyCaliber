#include "game/descriptor_15_image_scene.h"

extern Descriptor15Slot *D_801B8BE4;
void boot_resource_probe_dispatch_prepare(s32 id);
void func_00051e10(void);
void func_0004f1bc(void);
void func_001CF9C0(void);

static inline void release_resources(Descriptor15Resources *resources)
{
    Descriptor15Slot **slots = resources->slots;
    u32 index;

    for (index = 0; index < resources->set->n; index++) {
        if (slots[index] != 0) {
            resource_free(slots[index]->resource);
            slots[index]->resource = 0;
        }
    }
    resource_free(D_801B8BE4);
    D_801B8BE4 = 0;
    resource_free(resources->allocation);
    resources->allocation = 0;
    resource_free(resources->set);
    resources->set = 0;
}

void func_001E05B4(void)
{
    Descriptor15ImageScene *scene;
    s32 image_index;
    u32 entry_index;

    boot_resource_probe_dispatch_prepare(14);
    release_resources(&D_801B8BDC->animation.resources);
    scene = D_801B8BDC;
    resource_free(scene->camera.data);
    scene->camera.data = 0;
    for (image_index = 0; image_index < 19; image_index++) {
        if (D_801B8BDC->images[image_index] != 0) {
            resource_free(D_801B8BDC->images[image_index]);
            D_801B8BDC->images[image_index] = 0;
        }
    }
    for (entry_index = 0; entry_index < 3; entry_index++) {
        void **source = &D_801B8BDC->entries[entry_index].source;
        if (*source != 0) {
            resource_free(*source);
            *source = 0;
        }
    }
    resource_free(D_801B8BDC);
    D_801B8BDC = 0;
    func_00051e10();
    func_0004f1bc();
    func_001CF9C0();
}
