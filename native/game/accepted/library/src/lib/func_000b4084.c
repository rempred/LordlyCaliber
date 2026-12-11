#include "game/army_org.h"
#include "game/army_org_six_column_projection.h"

void func_000b4084(float *x, float *y)
{
    s32 index = *(s16 *)(g_army_org_workspace + 0x186);
    army_org_project_six_column_slot(x, y, index);
    *x += 15.0f;
    *y += 25.0f;
}

