#include "common/bcopy.h"
#include "common/types.h"

extern u16 D_80220E60[6];

void func_002603EC(s32 value, const void *values)
{
    u16 *state = D_80220E60;

    state[0] = value;
    bcopy(values, state + 1, 10);
}
