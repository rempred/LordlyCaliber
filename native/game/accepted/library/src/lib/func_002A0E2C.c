typedef unsigned char u8;
typedef signed short s16;
typedef struct {
    u8 pad00[0x11C];
    float x, y, z;
    u8 pad128[0x1D];
    u8 flags, selector, unitIndex;
} SceneActor;
typedef struct {
    float dx, dy, dz;
    s16 remaining;
    u8 paused;
} Motion;
typedef struct {
    s16 separation;
    u8 field2, otherSlot;
} Proximity;
typedef struct {
    u8 pad00[0x18];
    SceneActor *actors[28];
    Proximity *pairs[28];
    Motion *motions[28];
} Scene;
extern Scene *g_cutscene_scene_manager;
extern int __builtin_abs(int value);
s16 func_002A0E2C(SceneActor *actor)
{
    s16 i;
    for (i = 0; (unsigned short)i < 28; i++) {
        SceneActor *other = g_cutscene_scene_manager->actors[i];
        if (!other) continue;
        if (other == actor) continue;
        if (other->unitIndex == actor->unitIndex) continue;
        if (g_cutscene_scene_manager->pairs[i]) continue;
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
