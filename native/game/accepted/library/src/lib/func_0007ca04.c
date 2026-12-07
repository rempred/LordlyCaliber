#include "game/cold_boot_loader_options.h"

void func_0007ca04(void) {
    LoaderOption *option = D_801A76B8;
    if (D_800E9C0A.h2 == 0x100) {
        D_801A76B8[0].saved = 0;
    } else if (D_800E9C0A.h2 == 0x200) {
        D_801A76B8[0].saved = 1;
    } else {
        D_801A76B8[0].saved = 2;
    }
    (++option)->saved = 4 - (D_800E9C0A.h0 - 0x100) / 128;
    (++option)->saved = D_800E9C0A.b6;
    (++option)->saved = D_800E9C0A.b4;
    (++option)->saved = D_800E9C0A.b9;
    (++option)->saved = D_800E9C0A.bA;
    (++option)->saved = D_800E9C0A.bB;
    (++option)->saved = D_800E9C0A.bC;
    (++option)->saved = D_800E9C0A.b5;
    (++option)->saved = D_800E9C0A.b8;
    (++option)->saved = D_800E9C0A.bD;
    (++option)->saved = D_800E9C0A.bE;
    option[1].saved = D_800E9C0A.b7;
    D_800EA8CC(D_800E9C0A.b7 == 0);
}
