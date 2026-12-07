#include "common/types.h"
extern float __builtin_sqrtf(float value);
void func_002A1860(float *distance, float *points, float *coefficients, s16 count);
void func_002A1B7C(float *distance, float *x, float *y, float *coeff_x, float *coeff_y, s16 count)
{
    s32 i;
    distance[0] = 0.0f;
    for (i = 1; i < count; i++) {
        float dx = x[i] - x[i-1];
        float dy = y[i] - y[i-1];
        distance[i] = distance[i-1] + __builtin_sqrtf(dx * dx + dy * dy);
    }
    for (i = 1; i < count; i++)
        distance[i] /= distance[count-1];
    func_002A1860(distance, x, coeff_x, count);
    func_002A1860(distance, y, coeff_y, count);
}
