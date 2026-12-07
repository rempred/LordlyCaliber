#include "game/dispatch_path.h"

s16 func_002B6F40(float x, float y, float *point_x, float *point_y, s16 count)
{
    float dx = x - point_x[0];
    float dy = y - point_y[0];
    float nearest_distance = dx * dx + dy * dy;
    s16 nearest = 0;
    s16 index;

    for (index = 1; index < count; index++) {
        float distance;
        dx = x - point_x[index];
        dy = y - point_y[index];
        distance = dx * dx + dy * dy;
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = index;
        }
    }
    return nearest;
}
