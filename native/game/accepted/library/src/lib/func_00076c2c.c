#include "game/cold_boot_071280.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

extern void D_8017C4B4(int);
extern void D_80179034(void *, int, int);
extern char D_801A2630[];

void func_00076c2c(Panel *panel, s32 slot)
{
    s16 *entry = (s16 *)((u32)slot * 2 + (u32)panel);
    s16 value = entry[12];

    if (value != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;

        D_8017C4B4(value);
        D_80179034(D_801A2630, x + 8, y);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
