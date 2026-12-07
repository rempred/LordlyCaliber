#include "game/loader_scene.h"
#include "common/types.h"

extern const double D_80239220, D_80239228;
extern float func_0002d3e0(float, float);
extern float func_0029EAB0(float);

float func_0029D158(u8 *actor, float *point)
{
    float angle = func_0002d3e0(*(float *)(actor + 0x11C) - point[0],
                                point[2] - *(float *)(actor + 0x124));
    return func_0029EAB0((float)(angle * D_80239220 / D_80239228) + 180.0f);
}
