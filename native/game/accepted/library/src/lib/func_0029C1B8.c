#include "game/loader_scene.h"
#include "common/types.h"
typedef struct {
    s16 duration, elapsed;
    u8 from[3], current[3], to[3];
    u8 pad0D[0x43];
} ColorRecord;
extern u8 *g_cutscene_scene_manager;
extern volatile u8 D_801D0828, D_801D0829, D_801D082A, D_801D082B, D_801D082C;
void *resource_alloc(u32 bytes);
void *resource_free(void *ptr);
static __inline__ void store_color(s32 *start, s32 *end, s32 duration, s32 slot)
{
    s32 channel;
    ColorRecord *record = ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot];
    if (record) resource_free(record);
    ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot] = resource_alloc(0x50);
    for (channel = 0; channel < 3; channel++) {
        ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot]->from[channel] = start[channel];
        ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot]->current[channel] = start[channel];
        ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot]->to[channel] = end[channel];
    }
    ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot]->duration = duration;
    ((ColorRecord **)(g_cutscene_scene_manager + 0x1BB4))[slot]->elapsed = 0;
}

void func_0029C1B8(s32 *start, s32 *to, s32 duration, s32 slot)
{
    u32 index;
    s32 blue;
    if (slot == -1) {
        for (index = 0; index < 20; index++)
            store_color(start, to, duration, index);
    } else {
        store_color(start, to, duration, slot);
    }
    D_801D082C = 0x5F;
    D_801D0828 = ((volatile s32 *)start)[0];
    D_801D0829 = ((volatile s32 *)start)[1];
    blue = ((volatile s32 *)start)[2];
    D_801D082B = 0xFF;
    D_801D082A = blue;
}
