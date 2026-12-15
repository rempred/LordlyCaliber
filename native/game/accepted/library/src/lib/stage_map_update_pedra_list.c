/*
 * Open the Pedra list and handle cursor movement, help and cancellation.
 * On confirmation, close the list panel and enable the model viewer.
 */
#include "game/scenario_177ed0.h"
#include "game/panel_constructor.h"
#include "game/cold_boot_loader_panels.h"

extern void func_00052284(Panel *);
extern int event_flag_test(s16);
extern void func_0015DF10(u32);
extern u8 D_80218D90, D_80218D91, D_8021C9A5, D_80219EE8;
extern Panel *D_8021E2F0;
extern u16 *D_800C4BDC, *D_800C4C4C, *D_801F0CA0;

static inline u8 count_units(void) {
    u8 count = 0;
    int unit;
    for (unit = 0; unit < 6; unit++) {
        if (event_flag_test(unit + 5)) count++;
    }
    return count;
}

void func_0017B984(void) {
    u8 previous, count, ordinal;
    int available;
    int unit;
    switch (D_80218D90) {
    case 0:
        if (D_8021C9A5 == 0) {
            D_8021E2F0 = func_00051eb0(0x400, 0, func_0017A660, 152, 112, 168, 128, 70, 40, 250, 200);
            D_8021E2F0->flags |= 3;
        } else if (D_8021C9A5 >= 5) {
            D_80218D90 = 1;
            D_8021C9A5 = 0;
        }
        D_8021C9A5++;
        break;
    case 1:
        available = count_units();
        previous = D_80219EE8;
        if (func_0005526c(0x300) == 0) {
            if (*D_800C4BDC & 0x8000) {
                func_00052284(D_8021E2F0);
                D_80218D90 = 2;
                func_0015DF10(6);
            } else if (*D_800C4BDC & 0x4000) {
                func_00052284(D_8021E2F0);
                D_80218D90 = 3;
                func_0015DF10(1);
            } else if (*D_800C4C4C & 0x800) {
                D_80219EE8 = D_80219EE8 == 0 ? available - 1 : D_80219EE8 - 1;
            } else if (*D_800C4C4C & 0x400) {
                D_80219EE8 = D_80219EE8 < available - 1 ? D_80219EE8 + 1 : 0;
            } else if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300)) {
                ordinal = D_80219EE8;
                count = 0;
                for (unit = 0; unit < 6; unit++) {
                    if (event_flag_test(unit + 5)) {
                        if (count == ordinal) break;
                        count++;
                    }
                }
                func_00054e24(0x31000 | (unit + 92), 0x200, 152, 32, 168, 48, 24, 20, 296, 60);
                func_0015DF10(16);
            }
            if (previous != D_80219EE8) {
                func_0015DF10(2);
            }
        }
        break;
    case 2:
    case 3:
        if (D_8021C9A5 >= 11) {
            if (D_80218D90 == 2) {
                D_80218D91 = 1;
                D_80218D90 = 4;
            } else {
                D_80218D90 = 5;
            }
            D_8021C9A5 = 0;
        } else {
            D_8021C9A5++;
        }
        break;
    case 4:
    case 5:
        break;
    }
}
