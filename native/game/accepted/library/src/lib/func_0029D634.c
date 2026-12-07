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
extern Scene *D_8022A974;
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
extern Resident *D_801CE8BC;
extern int func_0029D4F0(int);

short func_0029D634(void)
{
    int i, count = 0;
    DrawEntry *entry;
    for (i = 0; i < D_801CE8BC->count; i++) {
        SceneObject *object = D_801CE8BC->objects[i];
        if (object && ((object->kind > 0) & (object->kind < 4))) {
            entry = &D_8022A974->entries[count];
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
        SceneActor *actor = D_8022A974->actors[i];
        if (actor) {
            entry = &D_8022A974->entries[count];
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
