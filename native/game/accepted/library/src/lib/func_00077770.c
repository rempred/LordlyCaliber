#include "game/cold_boot_071280.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

extern u8 *D_8019780C;
extern void D_8017C4B4(int);
extern void D_80179034(void *, int, int);
extern void D_80181504(s32, s32, s32);
extern int func_000238B0(char *, const char *, ...);
extern s32 func_000745c0(s32, void *, void *);
extern const char D_801A28B4[];
extern u8 D_801A28C8[], D_801A28CC[], D_801A28D4[], D_801A28E4[];
extern u8 D_801A28F8[], D_801A2910[];

void func_00077770(Panel *panel, s32 index)
{
    char text[32];
    s16 value = ((s16 *)((u32)panel + (u32)index * 2))[12];

    if (value != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 slot = -1;
        s32 mode;
        D_8017C4B4(value);
        mode = *(s32 *)(D_8019780C + 0x3C);
        switch (mode) {
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 101: {
            s32 selected = *(s32 *)(D_8019780C + 0x450 + 4 * *(s32 *)(D_8019780C + 0x50));
            if (selected != -1) {
                slot = selected;
            }
            break;
        }
        default:
            slot = *(s32 *)(D_8019780C + 0x44);
        }
        if (slot != -1) {
            func_000238B0(text, D_801A28B4, slot + 1);
            D_80179034(text, x + 20, y + 2);
            if (func_000745c0(slot, D_801A28C8, D_801A28CC)) {
                func_00078038(D_8019780C + (slot * 26 + 0x298), x + 20, y + 19, 0);
            } else {
                D_80179034(D_801A28D4, x + 12, y + 24);
                D_80179034(D_801A28E4, x + 12, y + 40);
            }
        } else {
            D_80179034(D_801A28F8, x + 12, y + 2);
            D_80179034(D_801A2910, x + 12, y + 24);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        D_80181504(x - 3, y + 12, panel->field34 + 2);
    }
}
