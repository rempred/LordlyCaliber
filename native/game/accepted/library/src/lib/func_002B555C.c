#include "game/cutscene_scene.h"
#include "game/dispatch_ribbon.h"
typedef float f32;
typedef struct {
    u8 unk0[0xF];
    u8 flag;
} Rec2B5;
extern u8 *g_cutscene_dispatch_state;
extern u8 D_8022A996;
extern u8 D_8022A9F0[];
extern u8 D_801969B0[];
typedef struct {
    u8 pad[0x818];
    f32 a;
    f32 b;
} Cam2B5;
static inline s32 func_002B5230(u8 *o, s32 k) {
    Rec2B5 *e = ((Rec2B5 **)o)[k];
    u8 n = o[0x86];
    Rec2B5 *end;
    if (n != 0) {
        end = e + (s32)((*(u32 *)((u8 *)(o) + (0xC))) >> 4) / 30 * n;
    loop:
        if (e < end) {
            (e++)->flag = 0;
            (e++)->flag = 0;
            goto loop;
        }
    }
    return 0;
}
void func_002B555C(void) {
    s32 i;
    for (i = 0; i < 20; i++) {
        u8 *o = (u8 *)(&g_cutscene_scene_manager->scores)[i];
        if (o != ((void *)0)) {
            CombatDrawCommand *g = g_display_list_cursor;
            g->first = 0xDE000000;
            g->second = (u32)D_8022A9F0;
            g_display_list_cursor = g + 1;
            func_002B8394((DispatchRibbon *)o, &g_display_list_cursor, (RibbonMatrix **)D_801969B0, D_8022A996, ((Cam2B5 *)g_cutscene_dispatch_state)->a,
                                     ((Cam2B5 *)g_cutscene_dispatch_state)->b);
            { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xDE) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)(D_8022A9F0); };
            func_002B5230(o, D_8022A996);
        }
    }
}
