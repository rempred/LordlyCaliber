/*
 * Measure cumulative 3D distance along a cutscene path and normalize it.
 * Build spline coefficients for X, Y and Z on the same distance scale.
 */
#include "common/types.h"
extern float __builtin_sqrtf(float value);
void func_002A1860(float *distance, float *points, float *coefficients, s16 count);
void func_002a33a4(float *distance, float *x, float *y, float *z, float *coeff_x, float *coeff_y, float *coeff_z, s16 count)
{
    s32 i;
    distance[0] = 0.0f;
    for (i = 1; i < count; i++) {
        float dx = x[i] - x[i-1];
        float dy = y[i] - y[i-1];
        float dz = z[i] - z[i-1];
        distance[i] = distance[i-1] + __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
    }
    for (i = 1; i < count; i++)
        distance[i] /= distance[count-1];
    func_002A1860(distance, x, coeff_x, count);
    func_002A1860(distance, y, coeff_y, count);
    func_002A1860(distance, z, coeff_z, count);
}
