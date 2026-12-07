#include "common/types.h"
#include "common/syncprintf.h"

extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *pointer);
extern char D_801EE3D0[];

void func_0011A540(float *x, float *y, float *coefficient, s32 count)
{
    float *width = resource_alloc(count * sizeof(float));
    float *slope = resource_alloc(count * sizeof(float));
    s32 i;

    if ((width == 0) | (slope == 0))
        func_00023940(D_801EE3D0);

    /* The endpoint coefficients are zero. Eliminate forwards, then substitute backwards. */
    coefficient[0] = 0.0f;
    coefficient[count - 1] = 0.0f;
    for (i = 0; i < count - 1; i++) {
        width[i] = x[i + 1] - x[i];
        slope[i + 1] = (y[i + 1] - y[i]) / width[i];
    }
    coefficient[1] = slope[2] - slope[1] - width[0] * coefficient[0];
    slope[1] = 2.0f * (x[2] - x[0]);
    for (i = 1; i < count - 2; i++) {
        float ratio = width[i] / slope[i];
        coefficient[i + 1] = slope[i + 2] - slope[i + 1] - coefficient[i] * ratio;
        slope[i + 1] = 2.0f * (x[i + 2] - x[i]) - width[i] * ratio;
    }
    coefficient[count - 2] -= width[count - 2] * coefficient[count - 1];
    for (i = count - 2; i > 0; i--)
        coefficient[i] = (coefficient[i] - width[i] * coefficient[i + 1]) / slope[i];

    resource_free(width);
    resource_free(slope);
}
