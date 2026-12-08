#include "game/battle_scene_steps.h"

#include "common/types.h"

typedef struct {
    u8 unknown[0x52C0];
    void *entries[256];
    u32 count;
} SceneList;

extern SceneList *g_battle_scene_context;

void func_001F0F90(void *record)
{
    u32 index;

    for (index = 0; index < g_battle_scene_context->count; index++) {
        if (g_battle_scene_context->entries[index] == record) {
            for (; index < g_battle_scene_context->count - 1; index++) {
                g_battle_scene_context->entries[index] = g_battle_scene_context->entries[index + 1];
            }
            g_battle_scene_context->entries[--g_battle_scene_context->count] = 0;
            return;
        }
    }
}
