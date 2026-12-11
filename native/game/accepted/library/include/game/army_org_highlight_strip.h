#ifndef GAME_ARMY_ORG_HIGHLIGHT_STRIP_H
#define GAME_ARMY_ORG_HIGHLIGHT_STRIP_H

#include "game/army_org_panel_draw.h"
#include "game/scenario_panel_rect.h"

#define ARMY_ORG_DRAW_HIGHLIGHT_STRIP(x, top, right, bottom, mode) { \
    u32 palette; \
    palette = (u32)ARMY_ORG_PANEL_ASSETS->palette + 0x880; \
    if ((mode) == 3) { palette = (u32)ARMY_ORG_PANEL_ASSETS->palette + 0x8A0; } \
    COMBAT_DRAW_PAIR(0xFD100000, palette); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((right))), 12, 12)) | \
                     COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((bottom))), 0, 12), \
                     COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((x))), 12, 12) | \
                     COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER((top))), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
                     COMBAT_DRAW_FIELD(-PANEL_CLIP((x), PANEL_QUARTER((x)), 136), 16, 16) | \
                     COMBAT_DRAW_FIELD(32 - PANEL_CLIP((top), ((top)) * 4, 1024), 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, 0x00880400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

#endif
