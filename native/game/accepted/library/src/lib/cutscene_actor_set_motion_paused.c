#include "game/cutscene_scene.h"

typedef struct {
    u8 unk0[0xC];
    s16 hC;
    u8 bE;
} BObj;
void cutscene_actor_set_motion_paused(s32 i, u8 v) {
    if (g_cutscene_scene_manager->motions[i] != ((void *)0)) {
        ((BObj *)g_cutscene_scene_manager->motions[i])->bE = v;
    }
}
