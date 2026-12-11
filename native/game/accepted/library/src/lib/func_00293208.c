#include "game/cutscene_panels.h"
#include "game/cutscene_sprite_rect.h"

extern u8 func_00042c30(void);

void func_00293208(Panel *panel) {
    s16 coord_shift;
    s32 step_shift;

    u8 mode = func_00042c30();
    coord_shift = 2;
    if (mode == 1) {
        coord_shift = 3;
        step_shift = 9;
    } else {
        step_shift = 10;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    CUTSCENE_LOAD_40X48(g_cutscene_panel_params->field00, g_cutscene_panel_params->field10);
    CUTSCENE_SCALED_RECT((panel->field34 - 48) << coord_shift, (panel->field30 + 5) << coord_shift,
                         (panel->field34 - 8) << coord_shift, (panel->field30 + 53) << coord_shift,
                         1 << step_shift);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
