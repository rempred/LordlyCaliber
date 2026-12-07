#include "common/types.h"
typedef struct { u32 flags; u8 index; } MapUnit;
extern MapUnit *D_801F0CB0[];
extern s32 D_801F367C, D_801F0DE0, D_801F3658, D_801F0E00;
extern s32 *D_801F39A8;
extern s8 D_801F3680;
extern u8 D_801F3674;
extern s16 D_801F36D0;
extern s32 *func_0010CEC0(void);
extern s32 func_801DD244(void), func_00156F38(void *, s32 *, s32);
extern void func_00131050(void), func_00147BDC(void *);
extern void func_0015DF10(u32);
extern void *resource_free(void *);

void func_0010D2B0(void)
{
    s32 *list = func_0010CEC0();
    s32 i, count, remaining, limit;
    if (list) {
        count = 0;
        for (i = 0; i < D_801F367C; ++i) {
            MapUnit *unit = D_801F0CB0[i];
            if ((unit->flags & 1) && unit->index < 30)
                count += (unit->flags & 0x30) == 0x30;
            if (!(unit->flags & 0x11))
                func_00147BDC(unit);
        }

        /* Both retail paths use the same capacity after querying the mode. */
        if (func_801DD244()) limit = 10;
        else limit = 10;
        remaining = 0;
        if (count < limit) remaining = limit - count;
        if (remaining) {
            D_801F0DE0 = 12;
            D_801F3658 = -1;
            D_801F39A8 = list;
            func_00131050();
            func_00156F38(0, D_801F39A8, D_801F0E00);
        } else {
            D_801F0DE0 = 9;
            D_801F3680 = -1;
            D_801F36D0 = 9;
            func_0015DF10(9);
            D_801F3674 = 1;
            resource_free(list);
        }
    } else {
        D_801F0DE0 = 9;
        D_801F3680 = -1;
        D_801F36D0 = 8;
        func_0015DF10(9);
        D_801F3674 = 1;
    }
}
