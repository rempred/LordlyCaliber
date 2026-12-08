#include "game/ovl09_draw.h"
#include "game/scenario_1b_resources.h"
#include "game/scenario_1b_scene.h"
#include "game/scenario_loader_draw.h"
#include "game/character_record.h"

extern u8 D_8021C9B3, D_8021C9B4;

extern char D_8021C93C[];
extern void *D_801ED404, *D_801ED408, *D_801ED40C;
void func_0015239C(u32 palette);
void bzero(void *, s32);
int sprintf(char *, const char *, ...);

#define PAIR COMBAT_DRAW_PAIR
#define DRAW_PORTRAIT(image, x, y) \
    { \
        PAIR(0xD7000002, 0x80008000); \
        PAIR(0xFD500000, image); \
        PAIR(0xF5500000, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, 0x073BF19A); \
        PAIR(0xE7000000, 0); \
        PAIR(0xF5480A00, 0); \
        PAIR(0xF2000000, 0x9C0BC); \
        func_00151F40(x + 6, y + 6, 0x1C); \
        func_001546C8(x + 6, y + 6, x + 46, y + 54); \
    }
void func_001B60AC(Panel *panel, s32 page)
{
    char name[128];
    s32 x, y;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page) < 255 && D_8021C9B3 ? PANEL_ALPHA(panel, page) : D_8021C9B3);
    PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)D_8021C9F8[0]);
    DRAW_PORTRAIT((u32)D_8021C9F0[0], x, y);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    {
        u8 blend = D_8021C9B3;
        if (!blend)
            func_000523b4(PANEL_ALPHA(panel, page));
        else
            func_000523b4(255 - blend);
    }
    PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)D_8021C9F8[1]);
    DRAW_PORTRAIT((u32)D_8021C9F0[1], x, y);
    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    bzero(name, 21);
    sprintf(name, D_8021C93C, g_player_character_records[(s8)panel->field22].record.name);
    if (D_8021C9B4) {
        func_0004ef34(name, x + 52, y + 8);
        func_0004ef34(D_801ED404, x + 52, y + 24);
        func_0004ef34(D_801ED408, x + 52, y + 40);
    } else {
        func_0004ef34(name, x + 52, y + 14);
        func_0004ef34(D_801ED40C, x + 52, y + 32);
    }
}
