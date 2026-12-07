#include "game/scenario_fade.h"

void *resource_free(void *pointer);

void func_001A32CC(void)
{
    CamSave *cameras = &D_80216BE0->cs;
    *cameras->cam = *cameras->saved;
    resource_free(cameras->saved);
    resource_free(D_80216BE0);
    D_80216BE0 = 0;
    D_80216BE4 = 0;
}
