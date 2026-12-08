#include "game/cold_boot_loader_79730.h"

extern u8 D_80196A9A;
extern u16 D_801A7AE0[][12];
s32 func_0004813c(s32 mask);
s32 event_flag_test(s16 flag);

void func_0007e148(void)
{
    s32 i;
    u8 selected = D_80197AF8->choices[D_80197AF8->selection];
    /* Retail keeps this disabled choice in a saved register. */
    s32 include_seven = 0;

    for (i = 0; i < 7; i++) D_80197AF8->choices[i] = 0xFF;
    i = 0;
    D_80197AF8->choices[i++] = 0;
    D_80197AF8->choices[i++] = 3;
    if (func_0004813c(0x80)) D_80197AF8->choices[i++] = 6;
    if (event_flag_test(1) && D_801A7AE0[(D_80196A9A & 63) - 1][0])
        D_80197AF8->choices[i++] = 2;
    if (include_seven) D_80197AF8->choices[i++] = 7;
    D_80197AF8->choices[i++] = 1;
    D_80197AF8->choices[i++] = 4;
    D_80197AF8->count = i;

    if (selected != D_80197AF8->choices[D_80197AF8->selection]) {
        for (i = 0; i < 7; i++) {
            if (D_80197AF8->choices[i] == selected) {
                D_80197AF8->selection = i;
                break;
            }
        }
    }
}
