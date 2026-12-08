#include "common/syncprintf.h"
#include "game/unit_record_lookup.h"
#include "game/stage_map_dialog_calls.h"
#include "game/dialog134.h"
#include "game/map_unit.h"

extern s32 D_801F0E00, D_801F0E04, D_801F0CA4, D_801F0DE0, D_80186FF0;
extern void *D_8018F500, *D_8018F504, *D_8018F508;
extern u8 D_800E9C16, D_801F0E10, D_801F365D;
extern char D_801EE460[];
extern s16 D_801F36D0;
extern void stage_prepare_battle_clash(s32, s32);
extern s32 func_0004813c(s32);
extern void func_80214F80(void);

s32 func_0011E514(void)
{
    MapUnit *unit;
    void *first, *second, *third;
    u8 *state = &D_801F0E10;
    s32 result;
    stage_prepare_battle_clash(D_801F0E00, D_801F0E04);
    unit = g_map_unit_ptrs[D_801F0E00];
    if (D_801F36D0 == -1) {
        func_00023940(D_801EE460);
        for (;;) {
        }
    }
    first = D_8018F500;
    second = D_8018F504;
    third = D_8018F508;
    if (D_801F0CA4 == 0x2E && D_800E9C16 == 2 && func_0012DA10(unit) && !func_0012DA9C(unit)) {
        result = 0;
        if (func_000ec9ec(0) & 1) {
            result = 1;
            do {
                *state = 0;
            } while (0);
            if (func_0004813c(8)) {
                D_80186FF0 = 1;
                D_801F0DE0 = 0;
                D_801F365D &= ~1;
                result = 3;
            }
        }
    } else if (func_801DD2B0(unit) || D_801F0CA4 == 0x2E || !func_0012DA10(unit) ||
               func_0012DA9C(unit)) {
        u8 choice;
        choice = func_00134830(D_801F36D0, first, second, third, 2, -1);
        result = 0;
        if ((choice == 1) | (choice == 3)) {
            *state = 0;
            result = 1;
            if (func_0004813c(8)) {
                D_80186FF0 = 1;
                D_801F0DE0 = 0;
                *state = 0;
                D_801F365D &= ~1;
                result = 3;
            }
        }
    } else {
        result = 0;
        func_80214F80();
        if (func_000ec9ec(0) & 1) {
            result = 1;
            *state = 0;
            if (func_0004813c(8)) {
                D_80186FF0 = 1;
                D_801F0DE0 = 0;
                *state = 0;
                D_801F365D &= ~1;
                result = 3;
            }
        }
    }
    return result;
}
