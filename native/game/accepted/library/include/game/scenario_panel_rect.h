#ifndef OB64_GAME_SCENARIO_PANEL_RECT_H
#define OB64_GAME_SCENARIO_PANEL_RECT_H

#include "common/types.h"
#include "game/combat_draw_commands.h"

/* The coordinates are quarter pixels. A negative screen origin advances the
 * texture coordinates by the clipped distance at the given texture scale. */
#define PANEL_QUARTER(pixel) ((s16)((pixel) << 2))
#define PANEL_POSITIVE(value) ((value) > 0 ? (value) : 0)
#define PANEL_NEGATIVE(value) ((value) < 0 ? (value) : 0)
#define PANEL_DELTA(pixel, scale) ((PANEL_QUARTER(pixel) * (s16)(scale)) >> 7)
#define PANEL_CLIP(pixel, test, scale) \
    ((test) < 0 ? ((s16)(scale) < 0 ? PANEL_POSITIVE(PANEL_DELTA(pixel, scale)) \
                                    : PANEL_NEGATIVE(PANEL_DELTA(pixel, scale))) : 0)
#define PANEL_RECT(x0, y0, x1, y1, s, t) { \
    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0); \
    { \
        CombatDrawCommand *rectangle = g_display_list_cursor++; \
        rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x1)), 12, 12) | \
                           COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y1)), 0, 12); \
        rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0)), 12, 12) | \
                            COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0)), 0, 12); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe1, 24, 8), \
            COMBAT_DRAW_FIELD(((s) << 5) - PANEL_CLIP(x0, PANEL_QUARTER(x0), 1 << 10), 16, 16) | \
            COMBAT_DRAW_FIELD(((t) << 5) - PANEL_CLIP(y0, (y0) << 2, 1 << 10), 0, 16)); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8), \
            COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16)); \
    } \
    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0); \
}

#endif
