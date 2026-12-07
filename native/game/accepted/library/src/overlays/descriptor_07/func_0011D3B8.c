#include "common/types.h"
#include "common/bcopy.h"

typedef struct {
    s32 index, field_04;
    u8 pad08[0x10];
    void (*callback)(void);
    u8 pad1C[8];
} MenuEntry;
extern s32 D_801E8FC8[], D_801E8FA4[], D_801E8FEC[];
extern MenuEntry D_801E8690[], D_801F3A70[];
extern s8 D_801F0E0F;
extern u8 D_80214EB9, D_801F0FE0, D_80214A66, D_801F365D;
extern s32 D_801F3658, D_801F0DE0, D_801F0DE8, D_80186FF0;
extern s32 func_00130794(void), func_00131660(void), func_0005c110(s32);
extern void func_00131050(void), func_00155290(u8, s32 *, u8, u8);

s32 func_0011D3B8(void)
{
    s32 result = 0;
    s8 *phase;
    phase = &D_801F0E0F;
    if (*phase == 0) {
        s32 *list;
        s32 count;
        if (func_00130794())
            list = D_801E8FC8;
        else if (func_0005c110(17))
            list = D_801E8FEC;
        else
            list = D_801E8FA4;
        count = 0;
        /* Slot 0x29 is conditional. Each accepted descriptor occupies 0x24 bytes. */
        if (*list != -1) {
            s32 pos = 0;
            do {
                if (list[pos] != 0x29 || func_00131660()) {
                    memcpy(&D_801E8690[list[pos]], &D_801F3A70[count], sizeof(MenuEntry));
                    D_801F3A70[count].index = count;
                    if (D_801F3A70[count].field_04 == -1)
                        D_801F3A70[count].index = -1;
                    ++count;
                }
                ++pos;
            } while (list[pos] != -1);
        }
        func_00131050();
        func_00155290(1, (s32 *)D_801F3A70, D_801F0FE0, 0);
        *phase = 1;
    } else {
        u32 selected = D_80214EB9;
        if ((u8)selected == 0xFF) {
            *phase = 0;
            D_801F3658 = -1;
            D_801F0DE0 = 0;
            D_801F0DE8 = 0;
            D_80214A66 = 0;
            D_801F365D &= ~1;
        } else if (!(selected & 0x80)) {
            *phase = 0;
            D_801F3A70[(u8)selected].callback();
            if ((D_80186FF0 == 2) | (D_80186FF0 == -1))
                result = D_80186FF0;
        }
    }
    return result;
}
