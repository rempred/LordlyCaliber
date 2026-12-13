#ifndef OB64_GAME_ROUTE_RECORD_H
#define OB64_GAME_ROUTE_RECORD_H

#include "common/types.h"

/* Allocated by func_0011AECC and stored at runtime unit offset 0xA4. */
typedef struct RouteRecord {
    float *field00, *field04, *field08, *field0C, *field10;
    s32 field14;
    float field18;
    float field1C;
} RouteRecord;

void stage_map_sample_xz_spline(float value, float *firstOut, float *secondOut, float *third,
    float *first, float *second, float *fourth, float *fifth, s32 count);
float stage_map_route_parameter_per_distance(RouteRecord *record);

#endif
