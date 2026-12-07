#include "game/route_record.h"

static inline float sample_coordinate(float value, float *knots, float *points,
                                      float *coefficients, s32 count)
{
    s32 lo = 0;
    s32 hi = count - 1;
    float span, offset;

    while (lo < hi) {
        s32 mid = (lo + hi) / 2;
        if (knots[mid] < value)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0)
        --lo;
    span = knots[lo + 1] - knots[lo];
    offset = value - knots[lo];
    return ((((coefficients[lo + 1] - coefficients[lo]) * offset / span
            + coefficients[lo] * 3.0f) * offset
           + ((points[lo + 1] - points[lo]) / span
              - (2.0f * coefficients[lo] + coefficients[lo + 1]) * span)) * offset + points[lo]);
}

void func_0011A9B8(float value, float *x_out, float *z_out, float *knots,
                   float *x, float *z, float *x_coefficients,
                   float *z_coefficients, s32 count)
{
    *x_out = sample_coordinate(value, knots, x, x_coefficients, count);
    *z_out = sample_coordinate(value, knots, z, z_coefficients, count);
}
