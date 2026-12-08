#include "common/types.h"

typedef struct DispatchLink {
    u8 prefix[12];
    struct DispatchLink *next;
} DispatchLink;

extern u8 *g_cutscene_scene_manager;
extern void *resource_free(void *pointer);

static __inline__ void release_record(u8 *record)
{
    DispatchLink *pending[64];
    DispatchLink *node = (DispatchLink *)(record + 8);
    s32 count, index;
    if (record != 0) {
        if (record[0] == 'B' && record[1] == '5') {
            count = 0;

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
}

void func_002AF93C(void)
{
    u32 slot;
    for (slot = 0; slot < 20; slot++) {
        u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x1C04))[slot];
        if (record) {
            if (record[0] != '7' || record[1] != '4') {
                release_record(((u8 **)(g_cutscene_scene_manager + 0x1C04))[slot]);
            }
        }
    }
}
