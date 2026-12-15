/*
 * Slide two battle result banners in from opposite edges.
 * Swap their positions for a loss and repeat the last strip for a draw.
 */
#include "game/battle_scene.h"
#include "game/battle_command_lists.h"
#include "game/image_1f_view.h"

extern void *battle_scene_get_cached_resource(s32);
extern s32 func_0020BFE4(void);
extern s32 func_00201E08(s32, s32, s32);
#define FRAME (g_battle_scene_context->phase_timer)
#define SIDE (g_battle_scene_context->result_code)
extern s32 battle_sum_descending_range(s32, s32);

/* Keep the two subtractions in source order for KMC. */
static inline int difference(int value, int offset) { return value - offset; }

void func_002187BC(void)
{
    Size1F *image = battle_scene_get_cached_resource(0x320922);
    s32 x1, y1, x2, y2, offset, alpha;
    s32 hold = func_0020BFE4() ? 60 : 30;
    s32 width = image->w;
    if (SIDE == 1) {
        x1 = 0; y1 = 32; x2 = 320 - width; y2 = 160;
    } else {
        x1 = 320 - width; y1 = 160; x2 = 0; y2 = 32;
    }
    alpha = 255;
    if (FRAME < 16) {
        offset = battle_sum_descending_range(16, FRAME);
        if (SIDE == 1) {
            x1 -= offset;
            x2 += offset;
        } else {
            x1 += battle_sum_descending_range(16, FRAME);
            x2 -= battle_sum_descending_range(16, FRAME);
        }
        alpha = FRAME * 255 / 16;
    } else if (FRAME < hold) {
        /* Keep both images at full opacity during the hold. */
    } else if (FRAME < hold + 16) {
        offset = battle_sum_descending_range(16, difference(hold, difference(FRAME, 16)));
        if (SIDE == 1) {
            x1 -= offset;
            x2 += offset;
        } else {
            x1 += offset;
            x2 -= offset;
        }
        alpha = (76 - FRAME) * 255 / 16;
    } else {
        return;
    }
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801E5AC0.tables.setup[2]);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_00201E08(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (SIDE == 2) {
        func_001F8DDC(image, 0, (u32)(image->h * 3 / 4), image->w, image->h / 4, x1, y1);
        func_001F8DDC(image, 0, (u32)(image->h * 3 / 4), image->w, image->h / 4, x2, y2);
    } else {
        func_001F8DDC(image, 0, image->h / 4, image->w, image->h / 4, x1, y1);
        func_001F8DDC(image, 0, image->h / 2, image->w, image->h / 4, x2, y2);
    }
}
