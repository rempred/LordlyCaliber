#include "game/scenario_fade.h"

void func_001A3768(void)
{
    CamSave *cameras = &D_80216BE0->cs;
    *cameras->cam = *cameras->saved;
}
