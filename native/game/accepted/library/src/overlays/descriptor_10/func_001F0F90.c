#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "common/types.h"

void func_001F0F90(void *record)
{
    u32 index;

    for (index = 0; index < (u32)g_battle_scene_context->field_56C0; index++) {
        if (((void **)g_battle_scene_context->field_52C0)[index] == record) {
            for (; index < (u32)g_battle_scene_context->field_56C0 - 1; index++) {
                ((void **)g_battle_scene_context->field_52C0)[index] =
                    ((void **)g_battle_scene_context->field_52C0)[index + 1];
            }
            ((void **)g_battle_scene_context->field_52C0)[--g_battle_scene_context->field_56C0] = 0;
            return;
        }
    }
}
