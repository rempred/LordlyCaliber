#include "game/scenario_loader_165fc0.h"
#include "game/panel_constructor.h"
#include "game/cold_boot_loader_panels.h"

extern u16 *D_800C4BDC, *D_800C4C4C;
extern u8 *D_8021EEF4;
extern u8 D_80220F20;
void func_0015DF10(u32);
void func_0016D5A0(s32, u8);

void func_0016C3F0(void) {
    u8 previous_selection;
    u16 buttons;
    u16 directions;
    u16 menu_buttons;
    u8 previous_item;
    u8 mode;
    Panel *list_panel;
    Panel *choice_panel;

    mode = D_8021EEF4[0x74];
    switch (mode) {
    case 4:
        break;
    case 0:
        buttons = *D_800C4BDC;
        if (buttons & 0x8000) {
            if ((s8)(*(Panel **)(D_8021EEF4 + 0x68))->field22 != 0) {
                func_0016D5A0(2, 0);
                D_8021EEF4[0x74] = 3;
            } else {
                func_0016D5A0(3, 0);
                D_8021EEF4[0x74] = 4;
                D_8021EEF4[0x5D] = 0x81;
            }
            func_0015DF10(6);
            return;
        }
        if (buttons & 0x4000) {
            func_0016D5A0(2, 0);
            D_8021EEF4[0x74] = 3;
            func_0015DF10(1);
            return;
        }
        previous_selection = D_8021EEF4[0x5E];
        directions = *D_800C4C4C;
        if (directions & 0x800) {
            D_8021EEF4[0x5E] = 0;
            (*(Panel **)(D_8021EEF4 + 0x68))->field22 = 0;
        } else if (directions & 0x400) {
            D_8021EEF4[0x5E] = 1;
            (*(Panel **)(D_8021EEF4 + 0x68))->field22 = 1;
        }
        if (D_8021EEF4[0x5E] != previous_selection) {
            func_0015DF10(2);
            return;
        }
        return;
    case 3:
        if ((*D_800C4BDC & 0x1000) && (func_0005526c(0x300) == 0) && (func_0005526c(0x1100) == 0)) {
            func_00054e24((D_8021EEF4[0x60] + 0x35) | 0x34000, 0x200, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(0x10);
            return;
        }
        if ((func_0005526c(0x300) == 0) && (func_0005526c(0x1100) == 0)) {
            menu_buttons = *D_800C4BDC;
            if (menu_buttons & 0x8000) {
                list_panel = func_00051eb0(4, 0, func_0016C98C, 0x54, 0x76, 0x5C, 0x7E, 0x54, 0x76, 0xEC, 0x8E);
                *(Panel **)(D_8021EEF4 + 0x64) = list_panel;
                list_panel->field23 = 0;
                choice_panel = func_00051eb0(4, 0, func_0015E670, 0xE4, 0x86, 0xEC, 0x8E, 0xB2, 0x8E, 0xEC, 0xAE);
                *(Panel **)(D_8021EEF4 + 0x68) = choice_panel;
                choice_panel->field22 = 0;
                D_8021EEF4[0x5E] = 0;
                D_8021EEF4[0x74] = 0;
                func_0015DF10(6);
                return;
            }
            if (menu_buttons & 0x4000) {
                func_0016D5A0(1, 2);
                D_8021EEF4[0x74] = 4;
                D_8021EEF4[0x5D] = 0x82;
                func_0015DF10(1);
                return;
            }
            previous_item = D_8021EEF4[0x60];
            if (*D_800C4C4C & 0x100) {
                if ((D_8021EEF4[0x60] != 2) && (D_8021EEF4[0x60] != 5)) {
                    D_8021EEF4[0x60]++;
                    D_8021EEF4[0x63] = D_8021EEF4[0x60] % 3;
                }
            } else if (*D_800C4C4C & 0x200) {
                if ((D_8021EEF4[0x60] != 0) && (D_8021EEF4[0x60] != 3)) {
                    D_8021EEF4[0x60]--;
                    D_8021EEF4[0x63] = D_8021EEF4[0x60] % 3;
                }
            }
            if (D_8021EEF4[0x60] != previous_item) {
                func_0015DF10(2);
            }
            D_80220F20 = D_8021EEF4[0x60] + 1;
        }
        break;
    }
}
