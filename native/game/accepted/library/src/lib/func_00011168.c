#include "game/dispatch_ribbon.h"

float func_0002cb50(float value, float *integer);
extern const double D_800AE400;

s32 func_00011170(float value)
{
    float integer;
    s32 result = (s32)value;
    if (func_0002cb50(value, &integer) > D_800AE400) {
        result++;
    }
    return result;
}
