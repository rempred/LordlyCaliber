typedef struct { short x, y, z; } Vertex;
typedef struct { unsigned short corner[3]; } Triangle;
typedef struct {
    unsigned short count;
    Triangle *triangles;
    Vertex *vertices;
    float (*planes)[4];
} Mesh;
extern unsigned char *g_cutscene_scene_manager;
extern float __builtin_sqrtf(float);

int func_002B1C64(short x, short z)
{
    float dx[4], dz[4];
    float best = 999999.0f;
    Mesh *mesh = *(Mesh **)(g_cutscene_scene_manager + 0x10);
    unsigned int match = mesh->count;
    unsigned int i, j;
    for (i = 0; i < mesh->count; i++) {
        Triangle *triangle = (Triangle *)(i * sizeof(Triangle) + (unsigned int)mesh->triangles);
        Vertex *vertices = mesh->vertices;
        Vertex *a = &vertices[triangle->corner[0]];
        Vertex *b = &vertices[triangle->corner[1]];
        Vertex *c = &vertices[triangle->corner[2]];
        short min_x, max_x, min_z, max_z;
        float distance;
        min_x = a->x;
        if (b->x < min_x) min_x = b->x;
        if (c->x < min_x) min_x = c->x;
        if (x < min_x) continue;
        max_x = a->x;
        if (b->x > max_x) max_x = b->x;
        if (c->x > max_x) max_x = c->x;
        if (x > max_x) continue;
        min_z = a->z;
        if (b->z < min_z) min_z = b->z;
        if (c->z < min_z) min_z = c->z;
        if (z < min_z) continue;
        max_z = a->z;
        if (b->z > max_z) max_z = b->z;
        if (c->z > max_z) max_z = c->z;
        if (z > max_z) continue;


        dx[0] = a->x - x;
        dz[0] = a->z - z;
        dx[1] = b->x - x;
        dz[1] = b->z - z;
        dx[2] = c->x - x;
        dz[2] = c->z - z;
        distance = 0.0f;
        for (j = 0; j < 3; j++) {
            distance += __builtin_sqrtf(dx[j] * dx[j] + dz[j] * dz[j]);
        }
        if (distance < best) {
            best = distance;
            match = i;
        }
    }
    return match;
}
