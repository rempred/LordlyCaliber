#include "game/cutscene_panels.h"
#include "game/cutscene_sprite_rect.h"

typedef struct {
    u8 field00[4];
    u8 left, top, right, bottom;
    u8 image;
    u8 intensity;
} GridArea;

extern u8 D_8023DF48[];
extern s32 D_8023DE40;
extern s32 D_8023DE44;
extern void func_0028C2A0(u8 mode);
extern void func_00290A78(u8 image);
extern void func_0028E13C(s32 slot);

#define CAP_EDGE(value, limit) do { if ((value) > (limit)) (value) = (limit); } while (0)
#define RECT_FIELD(pixel, shift) CUTSCENE_RECT_FIELD((pixel) * 4, shift)

void func_0028ED60(void) {
    s32 slot;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8023DF48);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    for (slot = 0; slot < 10; slot++) {
        GridArea *area;
        u8 *state;
        s32 left, top, right, bottom;
        s32 s, t;
        s32 origin_x;
        s32 edge_x, edge_y;
        s32 column;
        u32 intensity;

        area = (GridArea *)g_cutscene_panel_position_state->subjects[90 + slot];
        if (!area) {
            break;
        }
        if (slot == 1) {
            func_0028C2A0(1);
        }
        {
            CombatDrawCommand *shade = g_display_list_cursor++;
            CombatDrawCommand *sync;

            shade->first = 0xFA000000;
            intensity = area->intensity;
            sync = g_display_list_cursor++;
            sync->first = 0xE7000000;
            sync->second = 0;
            shade->second = (intensity << 24) | (intensity << 16) | (intensity << 8) | 255;
        }

        /* KMC uses these block boundaries when allocating the four screen edges
         * and scheduling the image load against the signed texture remainders. */
        do {
            column = area->left;
            state = (u8 *)g_cutscene_panel_position_state;
            origin_x = state[0x244];
            left = D_8023DE40 + (column - origin_x) * 60 - 12;
            top = D_8023DE44 + (area->top - state[0x245]) * 72 - 10;
            edge_x = D_8023DE40;
            edge_x += (area->right - (s16)(origin_x - 1)) * 60;
            right = edge_x + 12;
            edge_y = D_8023DE44;
            edge_y += (area->bottom - (s16)(state[0x245] - 1)) * 72;
            bottom = edge_y + 10;
        } while (0);

        do {
            if (left > 640) goto draw_markers;
            if (top > 480) goto draw_markers;
            if (right < -16) goto draw_markers;
            if (bottom < -16) goto draw_markers;
        } while (0);

        do {
wrap_left:
            if (left <= -64) {
                left += 64;
                goto wrap_left;
            }
        } while (0);
wrap_top:
        if (top <= -64) {
            top += 64;
            goto wrap_top;
        }
        CAP_EDGE(right, 640);
        CAP_EDGE(bottom, 480);

        do {
            s = area->left * 60 - 12;
            t = area->top * 72 - 10;
            s %= 64;
            t %= 64;
            func_00290A78(area->image);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE4000000 | RECT_FIELD(right, 12) | RECT_FIELD(bottom, 0),
                             RECT_FIELD(left, 12) | RECT_FIELD(top, 0));
            COMBAT_DRAW_PAIR(0xE1000000,
                             COMBAT_DRAW_FIELD(s * 16 - CUTSCENE_RECT_ORIGIN(left * 4, (s16)(left * 4), 512), 16, 16) |
                             COMBAT_DRAW_FIELD(t * 16 - CUTSCENE_RECT_ORIGIN(top * 4, top * 4, 512), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x02000200);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        } while (0);

draw_markers:
        func_0028E13C(slot);
    }
}
