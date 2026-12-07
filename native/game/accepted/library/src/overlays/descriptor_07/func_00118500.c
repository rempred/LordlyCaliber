#include "common/types.h"

typedef struct {
    u8 pad00[8];
    float x, y, z;
    s32 field14;
    float heading;
} HeadingPoint;

extern float func_0002d3e0(float, float);
extern const double D_801EE3B0;

float func_00118500(void *origin, void *destination)
{
    HeadingPoint *from = origin;
    HeadingPoint *to = destination;
    float dx = to->x - from->x;
    float dz = -(to->z - from->z);
    float heading;

    if (dx == 0.0f)
        heading = dz >= 0.0f ? 0.25f : 0.75f;
    else if (dz == 0.0f)
        heading = dx >= 0.0f ? 0.0f : 0.5f;
    else
        heading = func_0002d3e0(dz, dx) / D_801EE3B0;
    heading -= from->heading;
    if (heading < 0.0f) {
        do { heading += 1.0f; } while (heading < 0.0f);
    }
    while (heading >= 1.0f)
        heading -= 1.0f;
    return heading;
}
