#include "game/battle_scene_steps.h"

#include "common/types.h"

typedef struct {
    u8 unknown[0x52C0];
    void *entries[256];
    u32 count;
} SceneList;

extern SceneList *D_801CE8BC;

void func_001F0F90(void *record)
{
    u32 index;

    for (index = 0; index < D_801CE8BC->count; index++) {
        if (D_801CE8BC->entries[index] == record) {
            for (; index < D_801CE8BC->count - 1; index++) {
                D_801CE8BC->entries[index] = D_801CE8BC->entries[index + 1];
            }
            D_801CE8BC->entries[--D_801CE8BC->count] = 0;
            return;
        }
    }
}
