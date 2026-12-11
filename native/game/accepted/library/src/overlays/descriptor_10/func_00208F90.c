#include "game/combat_draw_commands.h"
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef struct {
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    s16 s;
    s16 t;
} Spr208;
extern Spr208 D_801CFA74[];
void func_00208F90(s32 x, s32 y, u16 k) {
    Spr208 *e = &D_801CFA74[k];
    s32 pad;
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE4) & ((0x01 << (8)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)((e->x1 + x) << 2)) > (0) ? ((s16)((e->x1 + x) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)((e->y1 + y) << 2)) > (0) ? ((s16)((e->y1 + y) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); _g->second = ((unsigned int)(((unsigned int)((0)) & ((0x01 << (3)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)((e->x0 + x) << 2)) > (0) ? ((s16)((e->x0 + x) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)((y + e->y0) << 2)) > (0) ? ((s16)((y + e->y0) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xE1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)(((e->s << 5) - (((s16)((e->x0 + x) << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)((e->x0 + x) << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)((e->x0 + x) << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)((e->x0 + x) << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)((e->x0 + x) << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)(((e->t << 5) - ((((y + e->y0) << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)((y + e->y0) << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)((y + e->y0) << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)((y + e->y0) << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)((y + e->y0) << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (0))))); }; { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xF1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (0))))); }; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
}
