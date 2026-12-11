#include "game/cutscene_scene.h"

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
extern u8 D_8018FC19;
extern int D_80197B14;
extern float func_001FF7EC(s16, s16);
extern float func_002B1F78(float, float);
extern void *func_00001330(unsigned int);
extern void *func_000016C4(void *);

static inline int iabs(int value)
{
    return value >= 0 ? value : -value;
}

static inline s16 find_neighbor(SceneActor *actor)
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
            int closeX = iabs((int)dx) < 20;
            int closeZ = iabs((int)dz) < 20;
            if (closeZ & closeX) return i;
        }
    }
    return -1;
}

void func_002A0EF0(void)
{
    s16 slot = 0;
    const int combatMode = 2;
    for (; (unsigned short)slot < 28; slot++) {
        Motion *motion = (Motion *)g_cutscene_scene_manager->motions[slot];
        SceneActor *actor;
        if (!motion) continue;
        actor = (SceneActor *)g_cutscene_scene_manager->actors[slot];
        if (D_8018FC19 == combatMode && (D_80197B14 & 8)) {
            s16 neighbor = find_neighbor(actor);
            if (neighbor != -1 && !(&g_cutscene_scene_manager->actors[28])[neighbor]) {
                Proximity *pair = func_00001330(sizeof(*pair));
                (&g_cutscene_scene_manager->actors[28])[neighbor] = pair;
                pair->otherSlot = slot;
            }
        }
        if (!motion->paused) {
            actor->x += motion->dx;
            actor->z += motion->dz;
            if (D_8018FC19 == combatMode && (actor->flags & 1)) {
                actor->y = func_001FF7EC((s16)actor->x, (s16)actor->z);
            } else if (D_8018FC19 == 0 && (actor->flags & 1)) {
                actor->y = func_002B1F78(actor->x, actor->z);
            }
            motion->remaining--;
        }
        if (!motion->remaining) {
            func_000016C4(motion);
            g_cutscene_scene_manager->motions[slot] = 0;
        }
        if (D_8018FC19 == combatMode && (actor->flags & 1)) {
            actor->y = func_001FF7EC((s16)actor->x, (s16)actor->z);
        }
    }
    for (slot = 0; (unsigned short)slot < 28; slot++) {
        int offset;
        CutsceneSceneManager *scene = g_cutscene_scene_manager;
        Proximity *pair;
        /* KMC barrier: preserves register allocation for slot, combatMode, and offset. */
        do {
            offset = (int)slot * sizeof(scene->actors[0]);
            pair = *(Proximity **)((u8 *)&scene->actors[28] + offset);
        } while (0);
        if (pair) {
            SceneActor *actor, *other;
            int otherSlot;
            /* KMC barrier: preserves register allocation for pair and actor pointers. */
            do {
                otherSlot = pair->otherSlot;
                actor = *(SceneActor **)((u8 *)scene->actors + offset);
                other = (SceneActor *)scene->actors[otherSlot];
            } while (0);

            if ((actor == 0) | (other == 0)) goto clear_pair;
            {
                float dz, distanceZ;
                float dx, distanceX;
                int nearX, nearZ;
                dz = actor->z - other->z;
                dx = actor->x - other->x;
                distanceZ = iabs((int)dz);
                distanceX = iabs((int)dx);
                nearZ = distanceZ < 20.0f;
                nearX = distanceX < 20.0f;
                if (nearZ & nearX) {
                    pair->separation = (20 - (s16)__builtin_sqrtf(distanceX * distanceX
                                                                + distanceZ * distanceZ)) / 2;
                    if (actor->z - other->z < 0.0f) pair->separation = -pair->separation;
                    continue;
                }
            }
clear_pair:
            func_000016C4(pair);
            *(Proximity **)((u8 *)&g_cutscene_scene_manager->actors[28] + offset) = 0;
        }
    }
}
