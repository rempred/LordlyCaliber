#include "game/scenario_188b60.h"
#include "game/map_unit.h"
#include "game/character_display_members.h"
#include "game/character_display_records.h"
#include "game/dialog134.h"

extern u8 D_8021B4A6, D_8021B4A5, D_8021B489, D_8019EE40;
extern u8 D_8021B484[5], D_801EACC0, D_80210219, D_801F365D, D_801F0FE1, D_801F0FDF, D_801F0FE0;
extern u8 D_801F36A0, D_8021B56C, D_8021B56D, D_8021B56E, D_8021B56F, D_80197AE6;
extern u8 D_80213EA5[][12];
extern s32 D_801F3618, D_801F3658, D_801F0DE0, D_801F0DE8, D_801F401C;
extern void *D_8018F500, *D_8018F504, *D_8018F508, *D_80214E80;
extern u16 *D_801F0CA0, *D_800C4BDC, *D_800C4C4C;
extern void func_00052284(Panel *panel);
extern s32 func_0012F530(void *unit);
extern s32 func_00130794(void);
extern void func_0015DF10(u32 sound);
extern void func_0015DF7C(void);
extern void func_0015E02C(u8 index);
extern void func_0015DFFC(void);
extern void func_00188CDC(void);
extern void *resource_free(void *pointer);

static __inline__ void close_panels(void)
{
    s32 i;
    D_8021B489 = 0;
    for (i = 4; i >= 0; i--) {
        if (D_8021B484[i]) func_00052284(D_8021B470.panels[i]);
    }
    D_801F3618 = -1;
    D_8021B4A5++;
}

void func_0018BAB4(void)
{
    s32 result, i;
    u8 index;
    if (D_8021B4A6) {
        result = func_001349BC(0x73, D_8018F500, D_8018F504, D_8018F508, 0, 2, 90);
        if (result == 1 && D_8019EE40 == 0) {
            D_8021B4A6 = 0;
            close_panels();
            D_801EACC0 |= 4;
            func_0015DF10(6);
        } else if ((result == 1 && D_8019EE40 == 1) || result == 3) {
            D_8021B4A6 = 0;
            func_0015DF10(1);
        }
        return;
    }
    if (D_8021B4A5) {
        if (++D_8021B4A5 < 11) return;
        D_8021B4A5 = 0;
        if (D_801EACC0 & 2) {
            D_801EACC0 &= ~2;
            for (i = 4; i >= 0; i--) {
                if (D_8021B484[i]) resource_free(D_8021B528[i]);
                resource_free(D_8021B558[i]);
            }
            resource_free(D_80214E80);
        }
        if (D_801EACC0 & 4) {
            D_801EACC0 = 0;
            D_80210219 = (D_80210219 & 15) | 0x10;
            func_0015DFFC();
            if (D_801F3658 < 30) {
                D_801F0DE0 = 4;
                D_801F0FE1 = func_0012F530(*(MapUnit **)((u32)g_map_unit_ptrs + D_801F3658 * 4));
                D_801F0FDF = 0;
                switch (D_801F0FE1) {
                case 3: case 6: D_801F0FE0 = 4; break;
                case 2: D_801F0FE0 = 2; break;
                case 1: case 4: case 5: D_801F0FE0 = 3; break;
                case 9: D_801F0FE0 = 1; break;
                }
            } else {
                D_801F3658 = -1;
                D_801F0DE0 = 0;
                D_801F0DE8 = 0;
                D_801F365D &= ~1;
            }
        }
        return;
    }
    if (D_801F3658 >= 30 && !(D_801EACC0 & 1)) {
        if (*D_800C4BDC & D_801F0CA0[0]) {
            D_801EACC0 |= 3;
            D_80210219 = (D_80210219 & 15) | 0x20;
            func_0015DF10(6);
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            D_801EACC0 |= 4;
            D_8021B4A5 = 10;
            func_0015DF10(1);
        }
        D_801F0DE8 = -1;
        D_801EACC0 |= 8;
        return;
    }
    D_801EACC0 |= 2;
    {
        u8 base_index = (D_801F36A0 & 1) << 1;
        if (D_801F401C >= 100) {
            index = base_index | 1;
        } else {
            index = base_index;
        }
    }
    if ((D_801F36A0 & 1) && !(D_801F36A0 & 2)) index += 2;
    if ((*D_800C4BDC & D_801F0CA0[3]) && !D_80213EA5[index][0] && !D_8021B56D) {
        func_0015DF7C();
        D_80213EA5[index][0] = 1;
        func_0015DF10(0x2E1);
        return;
    }
    if (D_80213EA5[index][0]) {
        func_0015E02C(index);
        return;
    }
    func_00188CDC();
    if (!D_8021B56D && !D_8021B56E) {
        if (*D_800C4BDC & D_801F0CA0[0]) {
            if (func_00130794() && D_80197AE6 == 4 && D_801F3658 < 30) {
                D_8021B4A6 = 1;
            } else {
                close_panels();
                D_801EACC0 |= 4;
            }
            func_0015DF10(1);
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            if (func_00130794() && D_80197AE6 == 4 && D_801F3658 < 30) {
                D_8021B4A6 = 1;
            } else {
                close_panels();
                if (D_801F3658 >= 30) {
                    D_801EACC0 &= ~1;
                    D_80210219 = (D_80210219 & 15) | 0x10;
                } else {
                    D_801EACC0 |= 4;
                }
            }
            func_0015DF10(1);
        } else {
            s32 selection;
            if (*D_800C4C4C & D_801F0CA0[6]) {
                {
                    s32 current;
                    s32 first;
                    current = D_8021B56C;
                    D_8021B56F = 0;
                    first = current == 0 ? 4 : current - 1;
                    for (selection = first; selection >= 0; selection--) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
                if (selection == -1) {
                    selection = 4;
                    for (; selection >= 0; selection--) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
            } else if (*D_800C4C4C & D_801F0CA0[7]) {
                {
                    u8 current;
                    s32 first;
                    D_8021B56F = 1;
                    current = D_8021B56C;
                    first = current == 4 ? 0 : current + 1;
                    for (selection = first; selection < 5; selection++) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
                if (selection == 5) {
                    selection = 0;
                    for (; selection < 5; selection++) {
                        if (D_8021B470.panels[selection]) break;
                    }
                }
            } else {
                return;
            }
            if (D_8021B56C != selection) {
                D_8021B56C = selection;
                func_0015DF10(6);
            }
        }
    }
}
