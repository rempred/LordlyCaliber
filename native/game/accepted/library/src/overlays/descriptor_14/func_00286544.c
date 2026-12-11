typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
extern s32 g_cutscene_script_cursor;
void cutscene_script_load(s32 a, s32 b);
extern u8 *g_cutscene_panel_params;
extern u8 D_80197778[];
extern s32 D_8018F1A4;
#include "game/boot_memory_copy.h"
void D_801707F4(void);
void D_8017230C(short a, s32 b, s32 c);
void D_80172394(void);
void D_801725B4(short a);
extern u8 D_801936A8;
typedef struct {
    u8 unk00[2];
    u16 hi;
    u8 mid;
    u8 lo;
} TimeStamp;
TimeStamp *D_8022EC34(u8 i);
s16 D_802394A0(s32 line);
void func_00286544(void) {
    u8 *e;
    D_8018F1A4 = (s32)D_80197778;
    *(s32 *)D_80197778 = g_cutscene_script_cursor;
    memcpy_aligned(D_80197778 + 0x44, g_cutscene_panel_params + 0x18, 6);
    memcpy_aligned(D_80197778 + 0x4A, g_cutscene_panel_params + 0x1E, 6);
    memcpy_aligned(D_80197778 + 4, g_cutscene_panel_params + 0x24, 0x40);
    e = (u8 *)D_8022EC34(D_802394A0(*(u16 *)(g_cutscene_panel_params + 0x1C)));
    D_801936A8 = 0x42;
    D_801725B4(-1);
    D_80172394();
    D_8017230C(1, 0, *e);
    D_801707F4();
    cutscene_script_load(3, 1);
}
