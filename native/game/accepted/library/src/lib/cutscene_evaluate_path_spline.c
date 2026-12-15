/*
 * Evaluate the three cutscene path splines at one parameter value.
 * Use the shared distance array and each axis's own points and coefficients.
 */
#include "common/types.h"

float func_002A1AA4(float t, float *distance, float *points, float *coefficients, s16 count);
inline void func_002a3554(float t, float *out_x, float *out_y, float *out_z,
                   float *distance, float *x, float *y, float *z,
                   float *coeff_x, float *coeff_y, float *coeff_z, s16 count)
{
    *out_x = func_002A1AA4(t, distance, x, coeff_x, count);
    *out_y = func_002A1AA4(t, distance, y, coeff_y, count);
    *out_z = func_002A1AA4(t, distance, z, coeff_z, count);
}
