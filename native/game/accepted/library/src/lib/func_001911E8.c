#include "common/types.h"
#include "game/cutscene_panels.h"
#include "game/runtime_unit_source.h"
#include "game/dialog134.h"

extern Panel *D_8021B170, *D_8021B174;
extern s32 D_8021B2A4, D_8021B2AC, D_8021B2B8;
extern s32 D_801F0DE0, D_801F3618, D_801F3658, D_801ED5B0;
extern u8 D_80210219, D_801F0FE1, D_801F0FDF, D_801F0FE0;
extern u16 *D_800C4BDC, *D_800C4C4C, *D_801F0CA0;
extern void func_00052284(Panel *panel);
extern void func_0015DF10(u32 value);
extern void func_0018F5B8(void);
#include "game/cold_boot_loader_panels.h"

void func_001911E8(void)
{
    /* KMC retains 16 bytes of local space below the saved registers. */
    u8 frame_space[16];
    s32 index;
    void *unit;
    s32 cursor, previous;
    if (D_8021B2A4 == -100) {
        if (D_8021B170) {
            func_00052284(D_8021B170);
        }
        if (D_8021B2AC != -1) {
            func_00052284(D_8021B174);
        }
        index = D_801F3658;
        D_801F0DE0 = 4;
        /* The selected-unit table starts 0x130 bytes before the state word.
         * Group the read and reset to retain the KMC store schedule. */
        do {
            unit = *(void **)((u32)&D_801F0DE0 - 0x130 + index * 4);
            D_8021B2A4 = 0;
        } while (0);
        D_801F3618 = -1;
        D_80210219 = 17;
        D_801F0FE1 = func_0012F530(unit);
        D_801F0FDF = 2;
        D_801F0FE0 = 1;
        return;
    }
    if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300)) {
        func_00054e24(0x3100B, 0x200, 0x98, 0x70, 0xA8, 0x80, 0x18, 0x64, 0x128, 0x8C);
        func_0015DF10(0x10);
        return;
    }
    if (func_0005526c(0x300)) {
        return;
    }
    if (D_8021B2B8 == 0) {
        cursor = D_801ED5B0;
        previous = cursor;
        if (*D_800C4C4C & 0x800) {
            if (cursor >= 3) {
                cursor -= 3;
            }
        } else if (*D_800C4C4C & 0x400) {
            if (cursor < 6) {
                cursor += 3;
            }
        }
        if (*D_800C4C4C & 0x200) {
            if (cursor < 3) {
                cursor += cursor < 2;
            } else if (cursor < 6) {
                cursor += cursor < 5;
            } else {
                cursor += cursor < 8;
            }
        } else if (*D_800C4C4C & 0x100) {
            if (cursor < 3) {
                cursor -= cursor > 0;
            } else if (cursor < 6) {
                cursor -= cursor >= 4;
            } else {
                cursor -= cursor >= 7;
            }
        }
        if (cursor != previous) {
            func_0015DF10(2);
        }
        D_801ED5B0 = cursor;
        if (*D_800C4BDC & D_801F0CA0[0]) {
            D_8021B2A4 = 1;
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            D_8021B2A4 = -1;
        }
    } else {
        s32 result = func_00134830(D_8021B2B8, 0, 0, 0, 1, -1);
        if ((result == 1) | (result == 3)) {
            D_8021B2B8 = 0;
        }
    }
    func_0018F5B8();
}
