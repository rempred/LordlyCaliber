#include "common/types.h"

typedef float f32;
extern const double D_801B4C58;
extern f32 __builtin_sqrtf(f32 value);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
void func_000FE8EC(f32 *distance, f32 *points, f32 *coefficients, s16 count);
void func_000feb30(f32 t, f32 *x, f32 *y, f32 *distance, f32 *points_x,
                   f32 *points_y, f32 *coefficients_x, f32 *coefficients_y, s16 count);

void func_000fed00(f32 *out_x, f32 *out_y, s16 samples, s16 count, f32 *x, f32 *y)
{
    s16 sample;
    s32 i;
    f32 *distance, *coeff_x, *coeff_y;

    if (count == 2) {
        f32 step_x = (x[1] - x[0]) / samples;
        f32 step_y = (y[1] - y[0]) / samples;
        out_x[0] = x[0];
        out_y[0] = y[0];
        for (sample = 1; sample < samples; sample++) {
            out_x[sample] = out_x[sample - 1] + step_x;
            out_y[sample] = out_y[sample - 1] + step_y;
        }
    } else {
        distance = resource_alloc(count * sizeof(f32));
        coeff_x = resource_alloc(count * sizeof(f32));
        coeff_y = resource_alloc(count * sizeof(f32));
        distance[0] = 0.0f;
        for (i = 1; i < count; i++) {
            f32 dx = x[i] - x[i-1];
            f32 dy = y[i] - y[i-1];
            distance[i] = distance[i-1] + __builtin_sqrtf(dx * dx + dy * dy);
        }
        for (i = 1; i < count; i++)
            distance[i] /= distance[count-1];
        func_000FE8EC(distance, x, coeff_x, count);
        func_000FE8EC(distance, y, coeff_y, count);
        for (sample = 0; sample < samples; sample++) {
            func_000feb30(D_801B4C58 / samples * sample, out_x, out_y, distance,
                          x, y, coeff_x, coeff_y, count);
            out_x++;
            out_y++;
        }
        resource_free(distance);
        resource_free(coeff_x);
        resource_free(coeff_y);
    }
}
