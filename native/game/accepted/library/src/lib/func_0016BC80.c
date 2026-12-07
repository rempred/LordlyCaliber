#include "game/scenario_loader_165fc0.h"
#include "game/panel_constructor.h"
#include "game/cold_boot_loader_panels.h"

extern u16 *D_800C4BDC, *D_800C4C4C;
extern u8 *D_8021EEF4;
extern u8 D_80220F00, D_80220F01, D_80220F02, D_80220F20;
void func_0015DF10(u32);
void func_0016D5A0(s32, u8);

void func_0016BC80(void) {
    u8 previous_selection, current_selection;
    u16 buttons;
    u16 directions;
    u16 menu_buttons;
    u8 previous_item;
    u8 mode;
    Panel *list_panel, *list_panel_second;
    Panel *choice_panel, *choice_panel_second;

    mode = D_8021EEF4[0x74];
    switch (mode) {
    case 4:
        break;
    case 0:
        buttons = *D_800C4BDC;
        if (buttons & 0x8000) {
            if ((s8)(*(Panel **)(D_8021EEF4 + 0x68))->field22 != 0) {
                func_0016D5A0(2, 0);
                D_8021EEF4[0x74] = 2;
                func_0015DF10(1);
            } else {
                func_0016D5A0(3, 0);
                D_8021EEF4[0x74] = 4;
                D_8021EEF4[0x5D] = 0x81;
                func_0015DF10(6);
            }
            return;
        }
        if (buttons & 0x4000) {
            func_0016D5A0(2, 0);
            D_8021EEF4[0x74] = 2;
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
        current_selection = D_8021EEF4[0x5E];
        goto selection_changed;
    case 1:
        if ((*D_800C4BDC & 0x1000) && !func_0005526c(0x300) && !func_0005526c(0x1100)) {
            func_00054e24((D_8021EEF4[0x5F] + 0x2E) | 0x34000, 0x200, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(16);
            return;
        }
        if (!func_0005526c(0x300) && !func_0005526c(0x1100)) {
            menu_buttons = *D_800C4BDC;
            if (menu_buttons & 0x8000) {
                D_8021EEF4[0x61] = D_8021EEF4[0x5F];
                if (D_8021EEF4[0x5F] < 3) {
                    D_8021EEF4[0x62] = D_8021EEF4[0x5F];
                    D_8021EEF4[0x63] = D_8021EEF4[0x5F];
                } else {
                    D_8021EEF4[0x74]++;
                }
                D_8021EEF4[0x60] = D_8021EEF4[0x62];
                func_0015DF10(6);
            } else if (menu_buttons & 0x4000) {
                list_panel = func_00051eb0(4, 0, func_0016C98C, 0x54, 0x78, 0x5C, 0x80, 0x54, 0x78, 0xEC, 0x90);
                *(Panel **)(D_8021EEF4 + 0x64) = list_panel;
                list_panel->field23 = 0;
                choice_panel = func_00051eb0(4, 0, func_0015E670, 0xE4, 0x88, 0xEC, 0x90, 0xB2, 0x90, 0xEC, 0xB0);
                *(Panel **)(D_8021EEF4 + 0x68) = choice_panel;
                choice_panel->field22 = 0;
                D_8021EEF4[0x5E] = 0;
                D_8021EEF4[0x74]--;
                func_0015DF10(1);
            } else {
                u8 *cursor = &D_8021EEF4[0x5F];
                previous_selection = D_8021EEF4[0x5F];
                if (*D_800C4C4C & 0x800) {
                    D_8021EEF4[0x5F] = (*cursor == 0 ? 0 : *cursor - 1);
                } else if (*D_800C4C4C & 0x400) {
                    D_8021EEF4[0x5F] = (*cursor >= 3 ? 3 : *cursor + 1);
                }
                current_selection = D_8021EEF4[0x5F];
selection_changed:
                if (current_selection != previous_selection)
                    func_0015DF10(2);
            }
        }
        break;
    case 2:
    case 3:
        if ((*D_800C4BDC & 0x1000) && !func_0005526c(0x300) && !func_0005526c(0x1100)) {
            func_00054e24((D_8021EEF4[0x60] + 0x32) | 0x34000, 0x200, 0x98, 0xAC, 0xA8, 0xBC, 0x18, 0xA0, 0x128, 0xC8);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(16);
            return;
        }
        if (!func_0005526c(0x300) && !func_0005526c(0x1100)) {
            menu_buttons = *D_800C4BDC;
            if (menu_buttons & 0x8000) {
                if (D_80220F00 != D_8021EEF4[0x62] || D_80220F01 != D_8021EEF4[0x63]) {
                    list_panel_second = func_00051eb0(4, 0, func_0016C98C,
                        0x54 - D_80220F02 * 8, 0x78, 0x5C, 0x80,
                        0x54 - D_80220F02 * 8, 0x78, 0xEC + D_80220F02 * 12, 0x90 + D_80220F02 * 14);
                    *(Panel **)(D_8021EEF4 + 0x64) = list_panel_second;
                    list_panel_second->field23 = 0;
                    choice_panel_second = func_00051eb0(4, 0, func_0015E670,
                        0xE4 + D_80220F02 * 12, 0x88 + D_80220F02 * 14, 0xEC + D_80220F02 * 12, 0x90 + D_80220F02 * 14,
                        0xB2 + D_80220F02 * 12, 0x90 + D_80220F02 * 14, 0xEC + D_80220F02 * 12, 0xB0 + D_80220F02 * 14);
                    *(Panel **)(D_8021EEF4 + 0x68) = choice_panel_second;
                    choice_panel_second->field22 = 0;
                    D_8021EEF4[0x5E] = 0;
                    D_8021EEF4[0x74] = 0;
                    func_0015DF10(6);
                } else {
                    func_0016D5A0(1, 2);
                    D_8021EEF4[0x74] = 4;
                    D_8021EEF4[0x5D] = 0x82;
                    func_0015DF10(1);
                }
            } else if (menu_buttons & 0x4000) {
                func_0016D5A0(1, 2);
                D_8021EEF4[0x74] = 4;
                D_8021EEF4[0x5D] = 0x82;
                func_0015DF10(1);
            } else {
                previous_item = D_8021EEF4[0x60];
                if (*D_800C4C4C & 0x800) {
                    if (D_8021EEF4[0x60] >= 3)
                        D_8021EEF4[0x60] = D_8021EEF4[0x62];
                } else if (*D_800C4C4C & 0x400) {
                    if (D_8021EEF4[0x60] < 3)
                        D_8021EEF4[0x60] = D_8021EEF4[0x63] + 3;
                } else if (*D_800C4C4C & 0x100) {
                    if (D_8021EEF4[0x60] != 2 && D_8021EEF4[0x60] != 5) {
                        D_8021EEF4[0x60]++;
                        (D_8021EEF4 + (u8)(D_8021EEF4[0x60] / 3))[0x62] = D_8021EEF4[0x60] % 3;
                    }
                } else if (*D_800C4C4C & 0x200) {
                    if (D_8021EEF4[0x60] != 0 && D_8021EEF4[0x60] != 3) {
                        D_8021EEF4[0x60]--;
                        (D_8021EEF4 + (u8)(D_8021EEF4[0x60] / 3))[0x62] = D_8021EEF4[0x60] % 3;
                    }
                }
                if (D_8021EEF4[0x60] != previous_item)
                    func_0015DF10(2);
                D_80220F20 = D_8021EEF4[0x60] + 1;
            }
        }
        break;
    }
}
