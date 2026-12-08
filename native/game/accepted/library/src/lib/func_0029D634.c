typedef struct {
    int x, y, z, depth;
    short kind, index;
} DrawEntry;
typedef struct {
    char pad00[0x18];
    struct SceneActor *actors[28];
    char pad88[0x2A0];
    DrawEntry entries[0];
} Scene;
extern Scene *g_cutscene_scene_manager;
typedef struct SceneActor {
    char pad00[0x11C];
    float x, y, z;
} SceneActor;
typedef struct {
    int field0, x, y, z, field10;
    unsigned char kind;
} SceneObject;
typedef struct {
    char pad00[0x52C0];
    SceneObject *objects[256];
    unsigned int count;
} Resident;
extern Resident *g_battle_scene_context;
extern int func_0029D4F0(int);

short func_0029D634(void)
{
    int i, count = 0;
    DrawEntry *entry;
    for (i = 0; i < g_battle_scene_context->count; i++) {
        SceneObject *object = g_battle_scene_context->objects[i];
        if (object && ((object->kind > 0) & (object->kind < 4))) {
            entry = &g_cutscene_scene_manager->entries[count];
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
        SceneActor *actor = g_cutscene_scene_manager->actors[i];
        if (actor) {
            entry = &g_cutscene_scene_manager->entries[count];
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
