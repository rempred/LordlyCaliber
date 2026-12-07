#include "game/dispatch_path.h"

extern float __builtin_sqrtf(float value);

float func_002B6FE4(float *point_x, float *point_y, s32 count)
{
    s32 index;
    float length = 0.0f;
    for (index = 0; index < count - 1; index++) {
        float dx;
        float dy;
        dx = point_x[index + 1] - point_x[index];
        dy = point_y[index + 1] - point_y[index];
        dx = dx * dx + dy * dy;
        length += __builtin_sqrtf(dx);
    }
    return length;
}
