#include "game/descriptor_15_image_scene.h"

extern Descriptor15Slot *D_801B8BE4;
void func_001D01F0(void *set);
void func_001DCAFC(SkelCE *set, Descriptor15Transform *transforms, Descriptor15Slot **slots);
void memset_00023780(void *buffer, s32 bytes);
void guMtxIdentF(float matrix[4][4]);

static inline void load_camera(Descriptor15CameraView *view)
{
    Descriptor15CameraData *camera;
    u32 *groups;
    s32 index;

    view->data = func_001CED40(0x395218, 1);
    camera = view->data;
    camera->groups = (u32 **)((u32)camera->groups + (u32)camera);
    camera->view = (float *)((u32)camera->view + (u32)camera);
    *camera->groups = (u32 *)((u32)*camera->groups + (u32)camera);
    groups = *camera->groups;
    for (index = 0; index < 10; index++) {
        if (groups[index] != 0) {
            u32 *entry = (u32 *)(groups[index] + (u32)camera);
            groups[index] = (u32)entry;
            *entry += (u32)camera;
        }
    }
    view->fovy = 12.88f;
    view->near_plane = 100.0f;
    view->far_plane = 500.0f;
    view->eye[0] = camera->view[0];
    view->eye[1] = camera->view[1];
    view->eye[2] = camera->view[2];
    view->at[0] = camera->view[3];
    view->at[1] = camera->view[4];
    view->at[2] = camera->view[5];
}

static inline void fill_slots(SkelCE *set, Descriptor15Slot **out)
{
    u32 index;

    D_801B8BE4 = resource_alloc(set->n * sizeof(*D_801B8BE4));
    for (index = 0; index < set->n; index++) {
        if (set->recs[index].h6 != 0) {
            out[index] = &D_801B8BE4[index];
        } else {
            out[index] = 0;
        }
    }
}

void func_001DCE74(void)
{
    Descriptor15ImageScene *scene = D_801B8BDC;
    Descriptor15Resources *resources = &scene->animation.resources;
    u32 bytes;

    resources->set = func_001CED40(0x395218, 0);
    func_001D01F0(resources->set);
    bytes = resources->set->n * sizeof(Descriptor15Transform) + resources->set->n * sizeof(Descriptor15Slot *);
    if (bytes & 63) {
        bytes = (bytes & ~63u) + 64;
    }
    resources->allocation = resource_alloc(bytes);
    memset_00023780(resources->allocation, bytes);
    resources->transforms = (Descriptor15Transform *)resources->allocation;
    resources->slots = (Descriptor15Slot **)(resources->allocation + resources->set->n * sizeof(Descriptor15Transform));
    fill_slots(resources->set, resources->slots);
    func_001DCAFC(resources->set, resources->transforms, resources->slots);
    guMtxIdentF(scene->animation.root.matrix);
    scene->animation.resources.frame = 10;
    scene->animation.root.scale = 1.0f;
    load_camera(&D_801B8BDC->camera);
}
