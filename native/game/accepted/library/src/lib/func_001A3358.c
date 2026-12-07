#include "game/scenario_fade.h"

extern s32 D_80216EF8;
extern const double D_80216F40;

s32 func_001A3358(void)
{
    if (!(D_80216F70 & 1))
        return 0;
    {
        float x = D_80216F40 - D_80216EF8 / 100.0f;
        float y = D_80216EF8 / 45.0f;
        if (x < 1.0f)
            x = 1.0f;
        if (y > 1.0f)
            y = 1.0f;
        D_80216BE0->scaleX = x;
        D_80216BE0->scaleY = y;
        D_80216EF8++;
    }
    return 0;
}
