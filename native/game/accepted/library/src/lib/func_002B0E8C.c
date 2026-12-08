#include "game/resource_dispatcher.h"
#include "common/types.h"

typedef struct DispatchLink {
    u8 prefix[12];
    struct DispatchLink *next;
} DispatchLink;

extern u8 *g_cutscene_scene_manager;
extern void *resource_free(void *pointer);

extern void *resource_dma_read(void *buffer, u32 key);
extern void *func_002B0BDC(s32 id);

void func_002B0E8C(s32 slot, s32 index, s32 group)
{
    u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x1C04))[slot];
    DispatchLink *node = (DispatchLink *)(record + 8);
    u32 *keys = 0;

    if (record) {
        if (record[0] == 'B' && record[1] == '5') {
            DispatchLink *pending[64];
            s32 count = 0;
            s32 index;

            while (node->next != 0) {
                pending[count++] = node->next;
                node = node->next;
            }
            for (index = 0; index < count; index++) {
                resource_free(pending[index]);
            }
        }
        resource_free(record);
    }
    if (index == -1) {
        ((u8 **)(g_cutscene_scene_manager + 0x1C04))[slot] = 0;
        resource_free(keys);
    } else {
        u32 *directory = resource_dma_read(0, 0x016B3D18);
        u32 key;
        keys = resource_dma_read(0, directory[group]);
        resource_free(directory);
        key = keys[index];
        resource_free(keys);
        ((u8 **)(g_cutscene_scene_manager + 0x1C04))[slot] = func_002B0BDC(key);
    }
}
