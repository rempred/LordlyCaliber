/*
 * Fit and sample cubic splines for cutscene paths and ribbons.
 * func_002A1EC4 uses normalized distances between control points,
 * with a linear path for exactly two points.
 */
#include "common/types.h"

typedef float f32;
typedef double f64;

f64 D_80239510[11];

extern f64 D_80239568[];
extern const double D_80239360;

float __builtin_sqrtf(float value);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);

void func_002A1860(f32 *x, f32 *y, f32 *coefficients, s16 count) {
    s32 i;
    f64 factor;
    coefficients[0] = 0.0f;
    coefficients[count - 1] = 0.0f;
    for (i = 0; i < count - 1; i++) {
        D_80239510[i] = x[i + 1] - x[i];
        D_80239568[i] = (y[i + 1] - y[i]) / D_80239510[i];
    }
    coefficients[1] = D_80239568[1] - D_80239568[0] - D_80239510[0] * coefficients[0];
    D_80239568[0] = 2.0f * (x[2] - x[0]);
    for (i = 1; i < count - 2; i++) {
        factor = D_80239510[i] / D_80239568[i - 1];
        coefficients[i + 1] = D_80239568[i + 1] - D_80239568[i] - coefficients[i] * factor;
        D_80239568[i] = 2.0f * (x[i + 2] - x[i]) - D_80239510[i] * factor;
    }
    coefficients[count - 2] -= D_80239510[count - 2] * coefficients[count - 1];
    for (i = count - 2; i > 0; i--) {
        coefficients[i] = (coefficients[i] - D_80239510[i] * coefficients[i + 1]) / D_80239568[i - 1];
    }
}

f32 func_002A1AA4(f32 t, f32 *x, f32 *y, f32 *coefficients, s16 count) {
    s32 lower = 0;
    s32 upper = count - 1;
    s32 middle;
    f32 interval;
    f32 left_coeff;
    f32 right_coeff;
    f32 offset;
    while (lower < upper) {
        middle = (lower + upper) / 2;
        if (x[middle] < t) {
            lower = middle + 1;
        } else {
            upper = middle;
        }
    }
    lower -= lower > 0;
    offset = t - x[lower];
    right_coeff = coefficients[lower + 1];
    left_coeff = coefficients[lower];
    interval = x[lower + 1] - x[lower];
    return (((right_coeff - left_coeff) * offset / interval + left_coeff * 3.0f) * offset +
            ((y[lower + 1] - y[lower]) / interval - (left_coeff + left_coeff + right_coeff) * interval)) * offset + y[lower];
}

void func_002A1B7C(float *distance, float *x, float *y, float *coeff_x, float *coeff_y, s16 count)
{
    s32 i;
    distance[0] = 0.0f;
    for (i = 1; i < count; i++) {
        float dx = x[i] - x[i - 1];
        float dy = y[i] - y[i - 1];
        distance[i] = distance[i - 1] + __builtin_sqrtf(dx * dx + dy * dy);
    }
    for (i = 1; i < count; i++)
        distance[i] /= distance[count - 1];
    func_002A1860(distance, x, coeff_x, count);
    func_002A1860(distance, y, coeff_y, count);
}

static inline f32 evaluate_spline(f32 x, f32 *t, f32 *y, f32 *coefficients, s16 count) {
    s32 lower = 0;
    s32 upper = count - 1;
    s32 middle;
    f32 offset;
    f32 interval;
    while (lower < upper) {
        middle = (lower + upper) / 2;
        if (t[middle] < x) {
            lower = middle + 1;
        } else {
            upper = middle;
        }
    }
    lower -= lower > 0;
    offset = x - t[lower];
    interval = t[lower + 1] - t[lower];
    return ((((coefficients[lower + 1] - coefficients[lower]) * offset) / interval + coefficients[lower] * 3.0f) * offset +
            ((y[lower + 1] - y[lower]) / interval - (2.0f * coefficients[lower] + coefficients[lower + 1]) * interval)) * offset + y[lower];
}

static void func_002A1CF4(f32 x, f32 *outA, f32 *outB, f32 *t, f32 *yA, f32 *yB, f32 *mA, f32 *mB, s16 count) {
    *outA = evaluate_spline(x, t, yA, mA, count);
    *outB = evaluate_spline(x, t, yB, mB, count);
}

void func_002A1EC4(f32 *out_x, f32 *out_y, s16 samples, s16 count, f32 *x, f32 *y)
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
            f32 dx = x[i] - x[i - 1];
            f32 dy = y[i] - y[i - 1];
            distance[i] = distance[i - 1] + __builtin_sqrtf(dx * dx + dy * dy);
        }
        for (i = 1; i < count; i++)
            distance[i] /= distance[count - 1];
        func_002A1860(distance, x, coeff_x, count);
        func_002A1860(distance, y, coeff_y, count);
        for (sample = 0; sample < samples; sample++) {
            func_002A1CF4(D_80239360 / samples * sample, out_x, out_y, distance,
                          x, y, coeff_x, coeff_y, count);
            out_x++;
            out_y++;
        }
        resource_free(distance);
        resource_free(coeff_x);
        resource_free(coeff_y);
    }
}
