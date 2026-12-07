#include "game/ovl09_draw.h"
#include "game/scenario_loader_draw.h"

extern s32 D_80214E90;
extern void *D_801F0CB0[];
extern u8 D_801971F2[][25], D_80195560[][52], D_80193BC0[][56];
extern void *D_8021315C[];
#include "game/unit_record_lookup.h"

void func_0015105C(Panel *panel, s32 slot)
{
    if (PANEL_ALPHA(panel, slot)) {
        s32 x = panel->field2C, y = panel->field30;
        s32 group = func_0012E968(D_801F0CB0[D_80214E90]);
        CombatDrawCommand *command = D_800E9BA0;
        command->first = 0xE7000000;
        command->second = 0;
        D_800E9BA0 = command + 1;
        func_000523b4(PANEL_ALPHA(panel, slot));
        func_0015394C();
        func_00151F40(x + 4, y + 4, 8);
        func_00151F40(x + 6, y + 18, 5);
        if (D_80214E90 < 30) {
            func_00151F40(x + 34, y + 4, 0);
            func_00151318(x + 52, y + 4, D_801969B8[group][0] & 127, 1);
        }
        func_00151F40(x + 96, y + 3, 6);
        func_00151634(x + 129, y + 4, D_801969B8[group][10], 2);
        func_001518FC(D_801969B8[group][9] - 1, x + 114, y + 30);
        func_001520E0(D_801F36C0 + 0x360, D_801F0B90 + (D_801969B8[group][8] * 128 + 0x11C8), 16, 16, 2);
        func_00151F40(x + 4, y + 28, 33);
        if (D_801969B8[group][1] & 128) {
            func_0004ef34(D_80195560[D_801971F2[D_801969B8[group][2]][0]], x + 44, y + 13);
        } else {
            func_0004ef34(D_80193BC0[D_801971F2[D_801969B8[group][2]][0]], x + 44, y + 13);
        }
        func_0004ef34(D_8021315C[D_801969B8[group][8]], x + 22, y + 28);
    }
}
