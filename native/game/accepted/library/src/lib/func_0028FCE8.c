#include "game/cutscene_panels.h"

static inline s32 position_word(PanelPositionState *state, s32 offset) {
    return *(s32 *)((u8 *)state + offset);
}

s32 func_0028FCE8(s32 test_only) {
    s32 x = position_word(g_cutscene_panel_position_state, 0x230) - 52;
    s32 y = position_word(g_cutscene_panel_position_state, 0x234) - 54;
    s32 slot;

    for (slot = 0; slot < 50; slot++) {
        PanelPositionState *state = g_cutscene_panel_position_state;
        PanelSubject *subject = state->subjects[slot];
        s32 left, top;

        if (subject == 0) {
            continue;
        }
        left = subject->pad00[4] * 60;
        top = subject->pad00[5] * 72;
        if (x < left || left + 60 < x) {
            continue;
        }
        if (y < top || top + 72 < y) {
            continue;
        }
        if (test_only == 1) {
            return 1;
        }
        if (state->field23C != 1) {
            PanelPositionState *cursor;
            state->field23E = slot;
            cursor = g_cutscene_panel_position_state;
            left = subject->pad00[4] - ((u8 *)cursor)[0x244];
            top = subject->pad00[5] - ((u8 *)cursor)[0x245];
            /* After the hit, the saved slot index is free to hold the quadrant. */
            slot = 0;
            if ((left == 4) | (top == 2)) {
                x = position_word(cursor, 0x1C4) - position_word(cursor, 0x1B8);
                y = position_word(cursor, 0x1EC) - position_word(cursor, 0x1E0);
                if (left < 4) {
                    x = 0;
                }
                if (left > 4) {
                    x = 1;
                }
                if (top < 2) {
                    y = 0;
                }
                if (top > 2) {
                    y = 1;
                }
                if (y > 0) {
                    slot = 2;
                }
                slot += x > 0;
            } else {
                if (top > 2) {
                    slot = 2;
                }
                slot += left > 4;
            }
            g_cutscene_panel_position_state->position = slot;
        }
        return 1;
    }
    return 0;
}
