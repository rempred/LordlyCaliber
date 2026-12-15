/*
 * Draw the stage map pause label near the bottom of the screen.
 * Suppress the label in modes 0x1B, 0x1C and 0x63 or when D_801F3A34 is set.
 */
#include "game/combat_draw_commands.h"
typedef unsigned char u8;
typedef signed int s32;
typedef unsigned int u32;
extern u8 D_801F3A34;
extern s32 D_801F0DE0;
extern unsigned short D_801E91D0[];
extern u8 D_801E9D10[];
void func_00113A90(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t, s32 ss, s32 ts);
void func_001151E4(void) {
    if (D_801F3A34 != 0) {
        return;
    }
    if ((u32)(D_801F0DE0 - 0x1B) < 2 || D_801F0DE0 == 0x63) {
        return;
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFCFFFFFF); _g->second = (0xFFFCF279); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3001001); _g->second = (0x8000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFD100000); _g->second = ((u32)D_801E91D0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE8000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5000100); _g->second = (0x7000000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE6000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF0000000); _g->second = (0x703C000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFD500000); _g->second = ((u32)D_801E9D10); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5500000); _g->second = (0x7080200); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE6000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF3000000); _g->second = (0x714F156); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5480C00); _g->second = (0x80200); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF2000000); _g->second = (0xBC034); };
    func_00113A90(0x88, 0xBA, 0xB8, 0xC8, 0, 0, 5, 5);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
}
