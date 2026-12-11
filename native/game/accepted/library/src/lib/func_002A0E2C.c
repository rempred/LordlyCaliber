#include "game/cutscene_scene.h"

typedef struct {
    u8 pad00[0x11C];
    float x, y, z;
    u8 pad128[0x1D];
    u8 flags, selector, unitIndex;
} SceneActor;
extern int __builtin_abs(int value);
s16 func_002A0E2C(SceneActor *actor)
{
    s16 i;
    for (i = 0; (unsigned short)i < 28; i++) {
        SceneActor *other = (SceneActor *)g_cutscene_scene_manager->actors[i];
        if (!other) continue;
        if (other == actor) continue;
        if (other->unitIndex == actor->unitIndex) continue;
        if ((&g_cutscene_scene_manager->actors[28])[i]) continue;
        {
            float dx = other->x - actor->x;
            float dz = other->z - actor->z;
            int closeX = __builtin_abs((int)dx) < 20;
            int closeZ = __builtin_abs((int)dz) < 20;
            if (closeZ & closeX) return i;
        }
    }
    return -1;
}
