#ifndef GAME_ARMY_ORG_PANEL_BORDER_H
#define GAME_ARMY_ORG_PANEL_BORDER_H

#include "common/types.h"

typedef struct {
    u32 reserved[2];
    u8 *image;
    u8 *palette;
} PanelBorderAssets;

void army_org_draw_bordered_menu_row(PanelBorderAssets *assets, s32 left, s32 top, s32 width, u8 palette);

#endif
