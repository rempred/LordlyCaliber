#include "game/scenario_panel_rect.h"

typedef struct {
    s16 end_top;
    s16 end_bottom;
    s16 start_top;
    s16 start_bottom;
    s16 step;
    s16 duration;
    s16 field0C;
} PanelBoundsTransition;

extern PanelBoundsTransition *D_8023DE38;
extern CombatDrawCommand D_8023DFB8[];
extern CombatDrawCommand D_8023E008[];
extern s32 func_00283D94(s32 end, s32 start, s32 step, s32 duration);
extern u8 func_00042c30(void);
extern void func_00290A78(u8 slot);

#define DRAW_FLAT_BAND(left, top, right, bottom) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(right * 4, 12, 12) | \
                     COMBAT_DRAW_FIELD(bottom * 4, 0, 12), \
                     COMBAT_DRAW_FIELD(left * 4, 12, 12) | COMBAT_DRAW_FIELD(top * 4, 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, 0); \
    COMBAT_DRAW_PAIR(0xF1000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

void func_00290D50(void) {
    s32 top;
    s32 bottom;

    if (D_8023DE38 == 0) {
        return;
    }
    top = func_00283D94(D_8023DE38->end_top, D_8023DE38->start_top,
                        D_8023DE38->step, D_8023DE38->duration);
    bottom = func_00283D94(D_8023DE38->end_bottom, D_8023DE38->start_bottom,
                           D_8023DE38->step, D_8023DE38->duration);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023DFB8);
    if (func_00042c30() == 0) {
        DRAW_FLAT_BAND(0, 0, 319, top);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_FLAT_BAND(0, bottom, 320, 240);
    } else {
        func_00290A78(0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        PANEL_RECT(0, 0, 640, top, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        PANEL_RECT(0, bottom, 640, 480, 0, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023E008);
}
