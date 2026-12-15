#include "game/battle_scene.h"
struct BattleQueueEntry;
typedef float f32;
extern f32 D_801D0700;
extern f32 D_801D0704;
extern f32 D_801D0720;
extern f32 D_801D0730;
void func_00020d40(f32 mf[4][4], f32 xEye, f32 yEye, f32 zEye, f32 xAt, f32 yAt, f32 zAt, f32 xUp, f32 yUp, f32 zUp);
typedef int (*Comparator)(const void *, const void *);
void func_002101DC(void *base, int count, int size, Comparator compare);
int func_0021C8DC(struct BattleQueueEntry **, struct BattleQueueEntry **);
void battle_scene_sort_draw_queue(void) {
    f32 mf[4][4];
    u32 i;
    func_00020d40(mf, D_801D0720, 0.0f, D_801D0704, D_801D0730, 0.0f, D_801D0700, 0.0f, 1.0f, 0.0f);
    for (i = 0; i < (u32)g_battle_scene_context->field_56C0; i++) {
        u8 *o = ((u8 **)g_battle_scene_context->field_52C0)[i];
        (*(f32 *)((u8 *)(o) + (0x10))) = mf[0][2] * (*(s32 *)((u8 *)(o) + (4))) + mf[1][2] * (*(s32 *)((u8 *)(o) + (8))) + mf[2][2] * (*(s32 *)((u8 *)(o) + (0xC))) +
                              mf[3][2];
    }
    if ((u32)g_battle_scene_context->field_56C0 != 0) {
        func_002101DC(g_battle_scene_context->field_52C0, (u32)g_battle_scene_context->field_56C0, 4, (Comparator)func_0021C8DC);
    }
}
