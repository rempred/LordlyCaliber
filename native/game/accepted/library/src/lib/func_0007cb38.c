#include "game/cold_boot_loader_options.h"

void func_0007cb38(void) {
    s32 index;
    LoaderOption *option = D_801A76B8;
    for (index = 0; index < 13; index++) {
        option[index].saved = option[index].value;
    }
    D_800E9C0A.h2 = ((2 - D_801A76B8[0].saved) * 256) + 0x100;
    D_800E9C0A.h0 = ((4 - D_801A76B8[1].saved) * 128) + 0x100;
    D_800E9C0A.b6 = D_801A76B8[2].saved;
    D_800E9C0A.b4 = D_801A76B8[3].saved;
    D_800E9C0A.b9 = D_801A76B8[4].saved;
    D_800E9C0A.bA = D_801A76B8[5].saved;
    D_800E9C0A.bB = D_801A76B8[6].saved;
    D_800E9C0A.bC = D_801A76B8[7].saved;
    D_800E9C0A.b5 = D_801A76B8[8].saved;
    D_800E9C0A.b8 = D_801A76B8[9].saved;
    D_800E9C0A.bD = D_801A76B8[10].saved;
    D_800E9C0A.bE = D_801A76B8[11].saved;
    D_800E9C0A.b7 = D_801A76B8[12].saved;
    D_800EA8CC(D_801A76B8[12].saved == 0);
}
