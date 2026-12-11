#include "game/cutscene_sprite_subject.h"
#include "game/cutscene_sprite_rect.h"


extern void func_0028BFE8(void);
extern u8 func_00042c30(void);

void func_002935F8(s16 x, s16 y, u8 alpha) {
    PanelSpriteSubject *subject = (PanelSpriteSubject *)g_cutscene_panel_position_state->subjects[g_cutscene_panel_position_state->field23D];
    s16 coord_shift;
    s32 step_shift;

    func_0028BFE8();
    if (func_00042c30() == 1) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xC8C8C800 | alpha);
        COMBAT_DRAW_PAIR(0xFC11FE23, 0xFFFFF3F9);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        coord_shift = 3;
        step_shift = 9;
    } else {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        coord_shift = 2;
        step_shift = 10;
    }
    {
        CUTSCENE_LOAD_40X48(subject->pixels, subject->sprite);
    }
    CUTSCENE_SCALED_RECT(x << coord_shift, y << coord_shift, (x + 40) << coord_shift,
                         (y + 48) << coord_shift, 1 << step_shift);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
