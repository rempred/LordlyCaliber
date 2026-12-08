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
extern unsigned char D_8018FC19;
extern float D_8022A734, D_8022A73C;
extern float D_8022A740, D_8022A748;
extern float D_8022A78C, D_8022A794;
extern float D_8022A798, D_8022A7A0;
typedef int (*Comparator)(const void *, const void *);
extern int func_002A17E0(const void *, const void *);
extern void func_0020FEEC(void *, int, int, Comparator);
extern void func_00020d40(float [4][4], float, float, float, float, float, float, float, float, float);

int func_0029D4F0(int count)
{
    int i;
    float view[4][4];
    if (D_8018FC19) {
        const float *eyeX = &D_8022A734;
        const float *eyeZ = &D_8022A73C;
        float atX = D_8022A740;
        float atZ = D_8022A748;
        func_00020d40(view, *eyeX, 0.0f, *eyeZ,
                      atX, 0.0f, atZ, 0.0f, 1.0f, 0.0f);
    } else {
        const float *eyeX = &D_8022A78C;
        const float *eyeZ = &D_8022A794;
        float atX = D_8022A798;
        float atZ = D_8022A7A0;
        func_00020d40(view, *eyeX, 0.0f, *eyeZ,
                      atX, 0.0f, atZ, 0.0f, 1.0f, 0.0f);
    }
    for (i = 0; i < count; i++) {
        DrawEntry *entry = &g_cutscene_scene_manager->entries[i];
        entry->depth = view[0][2] * entry->x + view[1][2] * entry->y
                     + view[2][2] * entry->z + view[3][2];
    }
    if (count >= 2) {
        func_0020FEEC(g_cutscene_scene_manager->entries, sizeof(DrawEntry), count, func_002A17E0);
    }
    return count;
}
