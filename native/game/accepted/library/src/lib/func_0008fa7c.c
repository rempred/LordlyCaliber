#include "game/army_org_panel_border.h"
#include "game/army_org_draw_calls.h"
#include "game/scenario_panel_rect.h"


typedef struct {
    u16 offsets[3];
} PanelBorderPalettes;

extern const PanelBorderPalettes D_801EF928;

#define LOAD_BORDER_TEXTURE(image) { \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(image)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x0708C240); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5400200, 0x0008C240); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C01C); \
}

void func_0008fa7c(PanelBorderAssets *assets, s32 left, s32 top, s32 width, u8 palette)
{
    PanelBorderPalettes colors = D_801EF928;
    s32 right = left + width;
    s32 bottom = top + 16;

    func_00087b30(assets->palette + colors.offsets[palette], assets->image + 0x140, 16, 16, 5);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(right * 4, 12, 12) | COMBAT_DRAW_FIELD(bottom * 4, 0, 12),
                     COMBAT_DRAW_FIELD(left * 4, 12, 12) | COMBAT_DRAW_FIELD(top * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    LOAD_BORDER_TEXTURE(assets->image + 0x1C0);
    PANEL_RECT(left - 4, top - 4, right, top + 4, 8, 0);
    PANEL_RECT(left - 4, top - 4, left + 4, bottom, 8, 0);
    PANEL_RECT(right - 4, top - 4, right + 4, bottom, 0, 0);
    LOAD_BORDER_TEXTURE(assets->image + 0x200);
    PANEL_RECT(left - 4, bottom - 4, right, bottom + 4, 8, 0);
    PANEL_RECT(right - 4, bottom - 4, right + 4, bottom + 4, 0, 0);
}
