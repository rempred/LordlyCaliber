typedef unsigned char u8;
typedef signed int s32;
typedef unsigned int u32;
extern s32 g_cutscene_script_cursor;
void cutscene_script_load(s32 a, s32 b);
extern u8 *g_cutscene_panel_params;
extern u8 D_80197778[];
extern s32 D_8018F1A4;
#include "game/boot_memory_copy.h"
void D_8023BD88(s32 a, s32 b);
void D_8023BC1C(s32 a);
void cutscene_script_load(s32 k, s32 b);
void func_00286620(void) {
    g_cutscene_script_cursor = *(s32 *)D_80197778;
    memcpy_aligned(g_cutscene_panel_params + 0x18, D_80197778 + 0x44, 6);
    memcpy_aligned(g_cutscene_panel_params + 0x1E, D_80197778 + 0x4A, 6);
    memcpy_aligned(g_cutscene_panel_params + 0x24, D_80197778 + 4, 0x40);
    D_8023BD88(10, 0x11);
    D_8023BC1C(10);
    D_8023BD88(11, 0x12);
    D_8023BC1C(11);
    D_8018F1A4 = 0;
    g_cutscene_panel_params[0x64] = 1;
    cutscene_script_load(4, 1);
}
