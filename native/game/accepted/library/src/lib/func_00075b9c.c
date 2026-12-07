#include "game/cold_boot_071280.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 pad[0x24];
    u8 *texture;
} TextureState;
extern u8 *D_801951AC;
extern void D_8017C4B4(int);
extern void D_80179034(void *, int, int);
extern void func_00075300(s32, s32, s32);
extern u8 D_801A2524[];
typedef struct {
    s8 *names[12];
} MonthNames;
typedef struct {
    u16 x[3];
} ColumnPositions;
extern const MonthNames D_801A24E8;
extern const ColumnPositions D_801A2518;
extern const char D_801A2520[];
extern s8 *strcpy_0002c950(s8 *, s8 *);
extern int func_000238B0(char *, const char *, ...);

void func_00075b9c(Panel *panel, s32 slot)
{
    char text[16];
    MonthNames months = D_801A24E8;
    ColumnPositions columns = D_801A2518;
    s32 x = panel->field2C;
    s32 y = panel->field30;

    D_8017C4B4(((s16 *)((u32)panel + (u32)slot * 2))[12]);
    strcpy_0002c950((s8 *)text, months.names[D_801951AC[0xAA] - 1]);
    D_80179034(text, x + columns.x[0], y + 4);
    func_000238B0(text, D_801A2520, (u8)(D_801951AC[0xAB] / 10U));
    D_80179034(text, x + columns.x[1], y + 4);
    func_000238B0(text, D_801A2520, (u8)(D_801951AC[0xAB] % 10U));
    D_80179034(text, x + columns.x[2], y + 4);
    D_80179034(D_801A2524, x + columns.x[D_801951AC[0x75]], y + 6);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x00008000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((TextureState *)D_801951AC)->texture + 0x60);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)((TextureState *)D_801951AC)->texture + 0x3E0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0705F2AB);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400600, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000BC01C);
    func_00075300(x + 8, y - 7, 10);
}
