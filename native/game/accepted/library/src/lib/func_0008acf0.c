#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_draw.h"
#include "game/scenario_panel_rect.h"

extern u8 D_801EE868[];

#define PANEL_SCALED_RECT(x, y, width, height, step) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((x) + (width))), 12, 12)) | \
                      COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((y) + (height))), 0, 12), \
                      COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x)), 12, 12) | \
                      COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y)), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
                      COMBAT_DRAW_FIELD(-PANEL_CLIP(x, PANEL_QUARTER(x), step), 16, 16) | \
                      COMBAT_DRAW_FIELD(-PANEL_CLIP(y, (y) * 4, step), 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, ((u32)(step) << 16) | (step)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

void func_0008acf0(s32 x, s32 y, s32 alpha, u8 mode)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
    COMBAT_DRAW_PAIR(0xFA000000, alpha <= 80 ? alpha | 0xFFFFFF00 : 0xFFFFFF50);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x2C0, ARMY_ORG_PANEL_ASSETS->image + 0x20E8, 96, 36, 9);
    if (mode == 0) {
        PANEL_SCALED_RECT(x, y, 144, 54, 768);
    } else {
        PANEL_SCALED_RECT(x, y, 96, 54, 1024);
    }
    COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
