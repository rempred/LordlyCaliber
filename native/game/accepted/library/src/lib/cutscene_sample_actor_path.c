/*
 * Generate X, Y and Z samples for a cutscene actor's path.
 * Step linearly between two points or sample a spline by normalized distance.
 */
#include "common/types.h"

typedef float f32;
extern const double D_80239370;
extern f32 __builtin_sqrtf(f32 value);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
void func_002A1860(f32 *distance, f32 *points, f32 *coefficients, s16 count);
f32 func_002A1AA4(f32 t, f32 *distance, f32 *points, f32 *coefficients, s16 count);

void func_002a3630(f32 *out_x, f32 *out_y, f32 *out_z, s16 samples, s16 count, f32 *x, f32 *y, f32 *z)
{
    s16 sample;
    s32 i;
    f32 *distance, *coeff_x, *coeff_y, *coeff_z;

    if (count == 2) {
        f32 step_x = (x[1] - x[0]) / samples;
        f32 step_y = (y[1] - y[0]) / samples;
        f32 step_z = (z[1] - z[0]) / samples;
        out_x[0] = x[0];
        out_y[0] = y[0];
        out_z[0] = z[0];
        for (sample = 1; sample < samples; sample++) {
            out_x[sample] = out_x[sample - 1] + step_x;
            out_y[sample] = out_y[sample - 1] + step_y;
            out_z[sample] = out_z[sample - 1] + step_z;
        }
    } else {
        distance = resource_alloc(count * sizeof(f32));
        coeff_x = resource_alloc(count * sizeof(f32));
        coeff_y = resource_alloc(count * sizeof(f32));
        coeff_z = resource_alloc(count * sizeof(f32));
        distance[0] = 0.0f;
        for (i = 1; i < count; i++) {
            f32 dx = x[i] - x[i-1];
            f32 dy = y[i] - y[i-1];
            f32 dz = z[i] - z[i-1];
            distance[i] = distance[i-1] + __builtin_sqrtf(dx * dx + dy * dy + dz * dz);
        }
        for (i = 1; i < count; i++)
            distance[i] /= distance[count-1];
        func_002A1860(distance, x, coeff_x, count);
        func_002A1860(distance, y, coeff_y, count);
        func_002A1860(distance, z, coeff_z, count);
        for (sample = 0; sample < samples; sample++) {
            f32 t = D_80239370 / samples * sample;
            *out_x = func_002A1AA4(t, distance, x, coeff_x, count);
            *out_y = func_002A1AA4(t, distance, y, coeff_y, count);
            *out_z = func_002A1AA4(t, distance, z, coeff_z, count);
            out_x++;
            out_y++;
            out_z++;
        }
        resource_free(distance);
        resource_free(coeff_x);
        resource_free(coeff_y);
        resource_free(coeff_z);
    }
}
