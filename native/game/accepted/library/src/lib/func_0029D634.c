#include "game/battle_scene.h"
#include "game/cutscene_scene.h"

typedef struct {
    int x, y, z, depth;
    short kind, index;
} DrawEntry;
typedef struct SceneActor {
    char pad00[0x11C];
    float x, y, z;
} SceneActor;
typedef struct {
    int field0, x, y, z, field10;
    unsigned char kind;
} SceneObject;
extern int func_0029D4F0(int);

short func_0029D634(void)
{
    int i, count = 0;
    DrawEntry *entry;
    for (i = 0; i < (u32)g_battle_scene_context->field_56C0; i++) {
        SceneObject *object = ((SceneObject **)g_battle_scene_context->field_52C0)[i];
        if (object && ((object->kind > 0) & (object->kind < 4))) {
            entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[count];
            entry->x = object->x;
            entry->y = object->y;
            entry->z = object->z;
            if (object->kind == 1) {
                entry->kind = 0;
            } else {
                entry->kind = object->kind;
            }
            entry->index = i;
            count++;
        }
    }
    for (i = 0; i < 28; i++) {
        SceneActor *actor = (SceneActor *)g_cutscene_scene_manager->actors[i];
        if (actor) {
            entry = &((DrawEntry *)&g_cutscene_scene_manager->field_0248[0x38])[count];
            entry->x = actor->x * 30.0f;
            entry->y = actor->y * 30.0f;
            entry->z = actor->z * 30.0f;
            entry->kind = 1;
            entry->index = i;
            count++;
        }
    }
    func_0029D4F0(count);
    return count;
}
