#include "game/army_org.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 unknown00[4];
    u8 *image;
    u8 *palette;
} ScreenResources;

typedef struct {
    u8 unknown00[0xC];
    s32 x, y;
    u8 unknown14[0xCC];
    s16 alpha[0];
} Window;

extern s32 D_80196A6C[];
extern u8 D_060047A0[];
void func_00087200(void *x, s32 y, s32 index);
void func_00087b30(void *palette, void *image, u16 width, u16 height, u16 mode);
void func_00088b10(s32 x, s32 y, s32 value, s32 digits);

void func_000a00f0(void *unused, u8 *screen, s32 slot)
{
    Window *window = (Window *)screen;
    s32 x, y;
    if (window->alpha[(u8)slot] == 0) {
        return;
    }
    x = window->x;
    y = window->y;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(((ScreenResources *)g_army_org_workspace)->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    func_00088b10(x + 4, y + 6, D_80196A6C[0], 7);
    func_00087b30(((ScreenResources *)g_army_org_workspace)->palette + 0x320,
                  ((ScreenResources *)g_army_org_workspace)->image + 0x2828, 0x30, 0x10, 2);
    func_00087200((void *)(x + 0x3A), y + 7, 0x1A);

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087200((void *)(x + 8), y - 6, 0x1E);
    func_00087200((void *)(x + 0x20), y - 6, 0x1F);
}
