#include "game/resource_dispatcher.h"
#include "common/types.h"

extern double __builtin_fsqrt(double value);

void func_002B17FC(u16 *a, u16 *b, u16 *c, float *plane)
{
    float nx = a[1] * (b[2] - c[2]) + b[1] * (c[2] - a[2]) + c[1] * (a[2] - b[2]);
    float ny = a[2] * (b[0] - c[0]) + b[2] * (c[0] - a[0]) + c[2] * (a[0] - b[0]);
    float nz = a[0] * (b[1] - c[1]) + b[0] * (c[1] - a[1]) + c[0] * (a[1] - b[1]);
    float length = __builtin_fsqrt(nx * nx + ny * ny + nz * nz);
    float distance;

    if (length != 0.0f) {
        nx /= length;
        ny /= length;
        nz /= length;
    }
    distance = nx * a[0] + ny * a[1] + nz * a[2];
    if (distance != 0.0f) distance = -distance;
    plane[0] = nx;
    plane[1] = ny;
    plane[2] = nz;
    plane[3] = distance;
}
