#include "game/class_sprite.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"

extern struct Panel *D_80218D80;
extern void *D_80218D84;
extern u16 *D_8021CA70;
extern u8 D_80193BC0_copy[][0x38];
extern char D_8021C9B0[];
extern signed char *D_801ED410;
extern u8 D_80193BD1[][0x38];

void D_8017C384(struct Panel *);
void D_8017C4B4(int);
void D_80200DD0(s32 x, s32 y, s32 index);
void D_80203558(s32 x0, s32 y0, s32 x1, s32 y1);
void D_80179034(void *, int, int);
int func_000238B0(char *, const char *, ...);
void bzero(void *p, s32 n);
void *func_000016C4(void *ptr);

void func_00177ED0(void) {
    if (D_80218D80 != 0) {
        D_8017C384(D_80218D80);
        D_80218D80 = 0;
    }
}

void func_00177F00(Panel *panel, s32 index) {
    s32 x;
    s32 y;
    char text[0x80];
    if (PANEL_ALPHA(panel, index) == 0) {
        return;
    }
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    D_8017C4B4(PANEL_ALPHA(panel, index));
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8021CA70);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x73FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80218D84);
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x73BF19A);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480A00, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x9C0BC);
    D_80200DD0(x + 6, y + 6, 0x1C);
    D_80203558(x + 6, y + 6, x + 0x2E, y + 0x36);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    bzero(text, 0x15);
    func_000238B0(text, D_8021C9B0, D_80193BC0_copy[(s8)panel->field22]);
    D_80179034(text, x + 0x34, y + 0xE);
    D_80179034(D_801ED410, x + 0x3E, y + 0x20);
}

void func_001781E0(s32 id) {
    D_80218D84 = D_8016FBE0(D_80193BD1[(u8)id][0], 0, &D_8021CA70);
    D_80218D80 = D_8017BFB0(0, 0, func_00177F00, 0x9C, 0x9C, 0xA4, 0xA4, 0x44, 0x82, 0xFC, 0xBE);
    D_80218D80->field22 = id;
}

void func_0017828C(void) {
    if (D_80218D84 != 0) {
        func_000016C4(D_80218D84);
        D_80218D84 = 0;
    }
}
