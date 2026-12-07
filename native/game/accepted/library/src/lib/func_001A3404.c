#include "game/scenario_fade.h"

extern s32 D_80216EFC;
extern const double D_80216F48;

s32 func_001A3404(void)
{
    if (!(D_80216F70 & 2))
        return 0;
    {
        float scale;
        if (D_80216EFC >= 120)
            D_80216EFC = 120;
        scale = D_80216F48 - D_80216EFC / 100.0f;
        D_80216BE0->unk3C = scale;
        D_80216BE0->unk40 = scale;
        D_80216EFC++;
    }
    return 0;
}
