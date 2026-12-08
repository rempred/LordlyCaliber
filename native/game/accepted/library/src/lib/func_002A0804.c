#include "game/loader_scene.h"
typedef signed short s16;

extern char *g_cutscene_scene_manager;

void func_8022E9E8(void *actor);

void func_002A0804(void)
{
    s16 index;

    if (*(unsigned char *)(g_cutscene_scene_manager + 0x1CB1) != 0) {
        return;
    }

    for (index = 0; index < 28; index++) {
        void *actor = *(void **)(g_cutscene_scene_manager + index * 4 + 0x18);

        if (actor != 0) {
            func_8022E9E8(actor);
        }
    }

    for (index = 0; index < 30; index++) {
        void *sprite = *(void **)(g_cutscene_scene_manager + index * 4 + 0x1AC0);

        if (sprite != 0) {
            func_8022EFB0(sprite);
        }
    }
}
