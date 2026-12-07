#include "game/dispatch_path.h"

extern void func_002A1EC4(float *out_x, float *out_y, s16 samples, s16 count, float *x, float *y);
extern void *resource_alloc_tree_scan(u32 bytes);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *pointer);
extern float func_0002d3e0(float, float);
extern const double D_80243D28, D_80243D30;

void func_002B669C(float *x, float *y, s32 count, DispatchPath *path)
{
    float *samples_x = resource_alloc_tree_scan(400 * sizeof(float));
    float *samples_y = resource_alloc_tree_scan(400 * sizeof(float));
    s32 half, index, samples;
    float length, angle;
    func_002A1EC4(samples_x, samples_y, 400, count, x, y);
    length = func_002B6FE4(samples_x, samples_y, 400);
    half = (s32)length / 2;
    path->length = length;
    resource_free(samples_x);
    resource_free(samples_y);
    samples = half * 2;
    path->x = resource_alloc(samples * sizeof(float));
    path->y = resource_alloc(samples * sizeof(float));
    func_002A1EC4(path->x, path->y, samples, count, x, y);
    path->anchors[0] = 0;
    path->anchors[count - 1] = samples - 1;
    for (index = 1; index < count - 1; index++) {
        path->anchors[index] = func_002B6F40(x[index], y[index], samples_x, samples_y, samples);
    }
    angle = func_0002d3e0(path->x[2] - path->x[0], path->y[2] - path->y[0]) * D_80243D28 / D_80243D30;
    path->count = half * 2;
    path->angle = angle;
}
