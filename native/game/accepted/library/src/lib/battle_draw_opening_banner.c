/*
 * Slide and fade the opening banner using the battle phase timer.
 * Draw the top quarter of image 0x320922 with timing set by func_0020BFE4.
 */
#include "game/battle_scene.h"
#include "game/battle_command_lists.h"
#include "game/image_1f_view.h"

extern void *battle_scene_get_cached_resource(s32);
extern s32 func_0020BFE4(void);
extern s32 func_00201E08(s32, s32, s32);
#define FRAME (g_battle_scene_context->phase_timer)
extern s32 battle_sum_one_to_n(s32);

/* Keep the two subtractions in source order for KMC. */
static inline int difference(int value, int offset) { return value - offset; }

void func_00217FB0(void)
{
    s32 x = 0, alpha, hold = func_0020BFE4() ? 60 : 30;
    Size1F *image = battle_scene_get_cached_resource(0x320922);
    if (FRAME < 16) {
        alpha = 0;
    } else if (FRAME < 32) {
        s32 full_offset = battle_sum_one_to_n(16);
        s32 frame_offset = battle_sum_one_to_n(FRAME - 16);
        x = difference(difference(160, full_offset), image->w / 2) + frame_offset;
        alpha = (FRAME - 16) * 255 / 16;
    } else if (FRAME < hold + 16) {
        x = 160 - image->w / 2;
        alpha = 255;
    } else {
        x = 160 - image->w / 2 + battle_sum_one_to_n(difference(difference(FRAME, 16), hold));
        alpha = 255 - (difference(difference(FRAME, 16), hold)) * 255 / 16;
    }
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801E5AC0.tables.setup[1]);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_00201E08(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001F8DDC(image, 0, 0, image->w, image->h / 4, x, 120 - image->w / 8);
}
