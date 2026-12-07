#include "common/types.h"

extern double __builtin_fsqrt(double);
extern void func_0011A540(float *, float *, float *, s32);

void func_0011A850(float *distance, float *x, float *z, float *x_coefficients,
                   float *z_coefficients, s32 count)
{
    s32 i;

    distance[0] = 0.0f;
    for (i = 1; i < count; ++i) {
        float dx = x[i] - x[i - 1];
        float dz = z[i] - z[i - 1];
        distance[i] = (double)distance[i - 1] + __builtin_fsqrt((double)(dx * dx + dz * dz));
    }
    for (i = 1; i < count; ++i) {
        float *end = (float *)((u32)count * 4 + (u32)distance);
        distance[i] /= end[-1];
    }
    func_0011A540(distance, x, x_coefficients, count);
    func_0011A540(distance, z, z_coefficients, count);
}
