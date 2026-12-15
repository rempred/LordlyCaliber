/*
 * Emit a textured rectangle for stage map labels and markers.
 * Clamp negative screen coordinates and adjust the starting texture
 * coordinates for the clipped portion.
 */
#include "game/combat_draw_commands.h"
typedef signed short s16;
typedef signed int s32;
typedef unsigned int u32;
void func_00113A90(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t, s32 ss, s32 ts) {
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE4) & ((0x01 << (8)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x1 << 2)) > (0) ? ((s16)(x1 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)(y1 << 2)) > (0) ? ((s16)(y1 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); _g->second = ((unsigned int)(((unsigned int)((0)) & ((0x01 << (3)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x0 << 2)) > (0) ? ((s16)(x0 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)(y0 << 2)) > (0) ? ((s16)(y0 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xE1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)(((s << ss) - (((s16)(x0 << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)(((t << ts) - (((y0 << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (0))))); }; { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xF1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (0))))); }; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
}
