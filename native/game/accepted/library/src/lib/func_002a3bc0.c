#include "game/loader_scene.h"
#include "common/types.h"
void *func_0002dfb8(void *out, u32 key);
u32 func_0002def4(u32 key);
void *func_0002e138(u32 key);
void *resource_free(void *pointer);
extern s32 *D_80238A90;

static __inline__ void load_coordinates(s32 resource_index)
{
    if (!D_80238A90) {
        u32 *keys = func_0002dfb8(0, 0x019A856A);
        u32 key = keys[resource_index];
        resource_free(keys);
        if (func_0002def4(key)) {
            s32 *table = func_0002e138(key);
            s32 count = table[1];
            s32 i;
            float *coordinates;
            s32 *values;
            D_80238A90 = table;
            values = table + table[2];
            coordinates = (float *)values;
            for (i = 0; i < count; i++) {
                float coordinate = (float)(*values / 1000) + 0.01;
                *coordinates++ = coordinate;
                values++;
            }
        }
    }
}
extern u8 *D_8022A974;
void *resource_alloc(u32 bytes);
void func_002a3630(float *, float *, float *, s16, s16, float *, float *, float *);
typedef struct {
    s32 length, index;
    float *x, *y, *z, *out_x, *out_y, *out_z;
    u8 pad20[0x50];
} SamplePath;

void func_002a3bc0(s32 resource, s32 slot, s32 path_index, s32 samples)
{
    SamplePath *path;
    s32 *table;
    s32 offset, count;
    load_coordinates(resource);
    {
    SamplePath *previous;
    previous = ((SamplePath **)(D_8022A974 + 0x2B8))[slot];
    if (previous) {
        resource_free(previous->out_x);
        resource_free(previous->out_y);
        resource_free(previous->out_z);
        resource_free(((SamplePath **)(D_8022A974 + 0x2B8))[slot]);
        ((SamplePath **)(D_8022A974 + 0x2B8))[slot] = 0;
    }
    }
    path = resource_alloc(sizeof(*path));
    ((SamplePath **)(D_8022A974 + 0x2B8))[slot] = path;
    path->out_x = resource_alloc(samples * sizeof(float));
    path->out_y = resource_alloc(samples * sizeof(float));
    path->out_z = resource_alloc(samples * sizeof(float));
    table = D_80238A90;
    path->length = samples;
    path->index = 0;
    offset = 0;
    count = 0;
    if (path_index < table[0]) {
        u32 byte_offset = path_index * 8 + 8;
        s32 *entry = (s32 *)(byte_offset + (u32)table);
        offset = entry[0];
        count = entry[1];
    }
    path->x = (float *)(table + offset);
    path->y = (float *)(table + (offset + count));
    path->z = (float *)(table + (offset + count * 2));
    func_002a3630(path->out_x, path->out_y, path->out_z, samples, count,
                  path->x, path->y, path->z);
}
