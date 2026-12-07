#include "game/scenario_17f9c0.h"

extern void *resource_free(void *pointer);

void func_00181F5C(void)
{
    *D_8018F58C = *D_8021AF00->saved;
    resource_free(D_8021AF00->saved);
    resource_free(D_8021AF00);
    D_8021AF00 = 0;
    D_8021AF04 = 0;
}
