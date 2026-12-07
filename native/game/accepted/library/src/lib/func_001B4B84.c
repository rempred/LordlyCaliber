#include "game/scenario_1b_scene.h"
#include "game/scenario_1b_resources.h"
#include "game/scenario_loader_draw.h"

extern u8 D_8018F481, D_8021C7FA;
extern s32 D_8021C9D4;

void func_0015239C(u32 palette);

#define PAIR COMBAT_DRAW_PAIR
#define LOAD_STRIP(address, load, tile) \
    { \
        PAIR(0xFD500000, address); \
        PAIR(0xF5500000, 0x07000000); \
        PAIR(0xE6000000, 0); \
        PAIR(0xF3000000, load); \
        PAIR(0xE7000000, 0); \
        PAIR(0xF5484000, 0); \
        PAIR(0xF2000000, tile); \
    }

void func_001B4B84(Panel *panel, s32 page)
{
    s32 elapsed, x, y, row, pass, offset;
    if (!PANEL_ALPHA(panel, page))
        return;
    PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    PAIR(0xE3001001, 0x8000);
    func_0015239C(D_8021C990_resources.strip_address + D_8021C7FA * 64);
    D_8021C7FA = D_8021C7FA + 1 >= 11 ? 0 : D_8021C7FA + 1;
    elapsed = D_8021C9D4 - 64;
    x = 32;
    if (elapsed < 48) {
        y = 140;
        offset = 24;
        for (row = 0; row < elapsed / 2; row++) {
            for (pass = 0; pass < 2; pass++) {
                LOAD_STRIP((u32)((u8 *)D_8021C990_resources.strip_address + (offset * 256 + 0x2C0)),
                           0x0707F040, 0x3FC000);
                func_00151F40(x, y + offset, 0x62);
                if (pass == 0)
                    offset -= 1 + row * 2;
            }
            offset += (row + 1) * 2;
        }
        PAIR(0xE7000000, 0);
    } else {
        if (elapsed < 112)
            y = 140;
        else {
            u8 minimum = D_8018F481 == 0x36 ? 65 : 40;
            s32 floor = minimum;
            s32 sliding;
            sliding = 140 - (elapsed - 112) * 2;
            y = sliding < floor ? floor : sliding;
        }
        for (row = 0; row < 6; row++) {
            LOAD_STRIP((u32)((u8 *)D_8021C990_resources.strip_address + (0x2C0 + row * 0x800)),
                       0x073FF040, 0x3FC01C);
            func_00151F40(x, y + row * 8, 0x63);
        }
        PAIR(0xE7000000, 0);
    }
}
