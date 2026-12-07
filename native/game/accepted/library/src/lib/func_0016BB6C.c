#include "game/scenario_loader_165fc0.h"
#include "game/cutscene_panels.h"

extern u8 *D_8021EEF4;
extern u8 D_8021EEF8, D_8021EEF9, D_8021EEFA;
extern u8 D_80214A60, D_80214A61, D_80214A62, D_80214A63;
extern u8 D_800E7A32[];
void func_0016C838(void);

void func_0016BB6C(s32 slot)
{
    Panel *selected = ((Panel **)(D_8021EEF4 + 0x64))[D_8021EEF4[0x77]];
    if ((D_8021EEF4[0x5D] & 3) &&
        selected->field18 == 0) {
        D_8021EEF8 = D_8021EEF4[0x61];
        D_8021EEF9 = D_8021EEF4[0x62];
        D_8021EEFA = D_8021EEF4[0x63];
        D_80214A61 = D_8021EEF8;
        D_80214A62 = D_8021EEF9;
        D_80214A63 = D_8021EEFA;
        D_80214A60 = D_8021EEF4[0x5D] & 0x7F;
        D_800E7A32[0] |= 2;
        return;
    }
    switch (D_8021EEF4[0x5C]) {
    case 0: func_0016BC80(); break;
    case 1: func_0016C3F0(); break;
    case 2: func_0016C838(); break;
    }
}
