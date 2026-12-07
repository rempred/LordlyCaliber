#include "game/scenario_17f9c0.h"

extern void *resource_alloc(u32 bytes);

void func_00181EB4(s32 argument)
{
    D_8021AF00 = resource_alloc(sizeof(*D_8021AF00));
    D_8021AF00->arg = argument;
    D_8021AF00->saved = resource_alloc(sizeof(Camera));
    *D_8021AF00->saved = *D_8018F58C;
    D_8021AF00->timer = 0;
    D_8021AF00->alpha = 255;
}
