/*
 * Draw a region of a TitleImageHeader image in horizontal strips.
 * Fit each strip to texture memory and adjust its origin for clipping.
 */
#include "game/combat_draw_commands.h"
unsigned int cutscene_image_tile_width(int format, unsigned int width);
#include "game/title_image_header.h"
void func_0028752C(TitleImageHeader *s, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f);
s32 cutscene_image_row_bytes(s32, u32);
void func_00286BD0(void *image, u32 textureMemory, u32 tile, int type, int format, int width, int height,
int x0, int y0, int x1, int y1, u32 palette, u32 cms, u32 cmt, u32 masks, u32 maskt, u32 shifts, u32 shiftt);
void func_0028752C(TitleImageHeader *img, s32 s, s32 t, s32 w, s32 h, s32 x, s32 y) {
    s32 bpr;
    s32 rows;
    s32 i;
    s32 n;
    s32 stride;
    s32 tt;
    bpr = cutscene_image_row_bytes(img->field03, w);
    rows = 0x1000 / bpr;
    if (img->pad00[2] == 2) {
        rows = 0x800 / bpr;
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    for (i = 0; i < h; i += rows) {
        n = rows;
        if (h - i < rows) {
            n = h - i;
        }
        stride = cutscene_image_tile_width(img->field03, img->width);
        tt = t + i;
        func_00286BD0((u8 *)img + 8, 0, 0, img->pad00[2], img->field03, stride, img->height, s, tt,
                                 s + cutscene_image_tile_width(img->field03, w) - 1, tt + n - 1, 0, 0, 0, 0, 0,
                                 0, 0);
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE4) & ((0x01 << (8)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)((x + w) << 2)) > (0) ? ((s16)((x + w) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)((y + i + n) << 2)) > (0) ? ((s16)((y + i + n) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); _g->second = ((unsigned int)(((unsigned int)((0)) & ((0x01 << (3)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x << 2)) > (0) ? ((s16)(x << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)((y + i) << 2)) > (0) ? ((s16)((y + i) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xE1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)(((s << 5) - (((s16)(x << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)(((tt << 5) - ((((y + i) << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)((y + i) << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)((y + i) << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)((y + i) << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)((y + i) << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (0))))); }; { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xF1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (0))))); }; };
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
}
