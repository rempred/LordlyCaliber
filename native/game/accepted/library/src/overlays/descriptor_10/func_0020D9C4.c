#include "game/battle_callbacks.h"

extern void *g_battle_scene_context;

int func_0020D9C4(void *descriptor)
{
    int i;
    for (i = 0; i < *(int *)((unsigned char *)g_battle_scene_context + 0x52BC); i++) {
        void *child = ((void **)((unsigned char *)descriptor + 0xC0))[i];
        BattleChildCallback callback = *(BattleChildCallback *)child;
        callback(child);
    }
    return 1;
}
