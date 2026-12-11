#include "common/types.h"
#include "game/display_list_cursor.h"

extern float D_80196AF4, D_801977D0;
extern s32 D_801939C8, D_80197AF4;

void func_0004c848(s32 x0, s32 y0, s32 x1, s32 y1, s32 s0, s32 t0, s32 s1, s32 t1, s32 tile)
{
    s32 high_x;
    float scale_y;
    float scale_x;
    s32 offset_y;
    s32 width;
    s32 height;
    s32 offset_x;
    s32 right;
    s32 bottom;
    s32 left;
    s32 top;
    s32 s_start;
    s32 t_start;
    s32 left_pixel;
    s32 top_pixel;
    s32 s_span;
    s32 t_span;
    s32 clipped_bottom;
    u32 s_bits;
    s32 t_step;
    s32 s_step;
    s32 t_bits;
    s32 clipped_right;
    s32 tile_and_origin;
    CombatDrawCommand *step_command;
    CombatDrawCommand *rectangle;
    CombatDrawCommand *origin_command;
    CombatDrawCommand *sync;

    scale_x = D_80196AF4;
    scale_y = D_801977D0;
    offset_x = D_801939C8;
    left_pixel = (s32)(scale_x * (float)x0) + offset_x;
    left = left_pixel * 4;
    offset_y = D_80197AF4;
    top_pixel = (s32)(scale_y * (float)y0) + offset_y;
    top = top_pixel * 4;
    right = ((s32)(scale_x * (float)(x1 + 1)) + offset_x) * 4;
    bottom = ((s32)(scale_y * (float)(y1 + 1)) + offset_y) * 4;
    s_start = s0 * 32;
    t_start = t0 * 32;
    width = (right - left) >> 2;
    s_span = (s32)(((u32)s1 - (u32)s0 + 1U) << 10);
    if (width != 1) {
        s_step = (s_span / (width - 1)) - 1;
    } else {
        s_step = s_span - 1;
    }

    t_span = (s32)(((u32)t1 - (u32)t0 + 1U) << 10);
    height = (bottom - top) >> 2;
    if (height != 1) {
        t_step = (t_span / (height - 1)) - 1;
    } else {
        t_step = t_span - 1;
    }

    if ((right >= 0) & (bottom >= 0)) {
        if ((left < 1280) & (top < 960)) {
            clipped_right = right;
            /* The sync and rectangle share a packet base. */
            rectangle = g_display_list_cursor;
            g_display_list_cursor = rectangle + 1;
            rectangle[0].first = 0xE7000000;
            g_display_list_cursor = rectangle + 2;
            rectangle[0].second = 0;
            if (clipped_right > 1280) clipped_right = 1280;
            high_x = (clipped_right & 0xFFF) << 12;
            clipped_bottom = bottom;
            if (clipped_bottom > 960) clipped_bottom = 960;
            rectangle[1].first = (high_x | 0xE4000000) | (clipped_bottom & 0xFFF);
            tile_and_origin = (tile & 7) << 24;
            if (left >= 0) {
                tile_and_origin |= (left & 0xFFF) << 12;
            }
            rectangle[1].second = tile_and_origin;
            if (top >= 0) {
                rectangle[1].second = tile_and_origin | (top & 0xFFF);
            }
            /* Publish the texture commands through the ordered cursor alias. */
            origin_command = gTitleCardDisplayListCursor++;
            origin_command[0].first = 0xE1000000;
            if (left < 0) {
                s_bits = (u32)(s_start + ((-left * s_step) >> 7)) << 16;
            } else {
                s_bits = (u32)s_start << 16;
            }
            if (top < 0) {
                t_bits = (t_start + ((-top * t_step) >> 7)) & 0xFFFF;
            } else {
                t_bits = t_start & 0xFFFF;
            }
            ((volatile CombatDrawCommand *)origin_command)[0].second = s_bits | t_bits;
            step_command = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = step_command + 1;
            step_command[0].first = 0xF1000000;
            step_command[0].second = ((u32)s_step << 16) | (t_step & 0xFFFF);
            gTitleCardDisplayListCursor = step_command + 2;
            step_command[1].first = 0xE7000000;
            step_command[1].second = 0;
        }
    }

    sync = gTitleCardDisplayListCursor;
    gTitleCardDisplayListCursor = sync + 1;
    sync[0].first = 0xE7000000;
    sync[0].second = 0;
}
